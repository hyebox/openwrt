// SPDX-License-Identifier: GPL-2.0
/*
 * ZTE ZX279131 Denali parallel NAND controller front-end.
 *
 * This is a conservative bring-up driver for the HX3-4sPro board.  The
 * controller is initialized by firmware, so this front-end deliberately
 * does not request clocks or resets which are absent from the original DTB.
 * NAND is read-only by default until the original OOB layout and write path
 * have been validated against the vendor driver.
 */

#include <linux/bitops.h>
#include <linux/dma-mapping.h>
#include <linux/io.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/slab.h>

#include "denali.h"

#define ZX279131_DENALI_REVISION	0x0500

NAND_ECC_CAPS_SINGLE(zx279131_ecc_caps, denali_calc_ecc_bytes, 512, 4);

static int denali_zx279131_chip_init(struct denali_controller *denali,
				    struct device_node *chip_np)
{
	struct denali_chip *dchip;
	u32 bank;
	int nsels, i, ret;

	nsels = of_property_count_u32_elems(chip_np, "reg");
	if (nsels <= 0)
		return nsels ? nsels : -EINVAL;

	dchip = devm_kzalloc(denali->dev, struct_size(dchip, sels, nsels),
			     GFP_KERNEL);
	if (!dchip)
		return -ENOMEM;

	dchip->nsels = nsels;

	for (i = 0; i < nsels; i++) {
		ret = of_property_read_u32_index(chip_np, "reg", i, &bank);
		if (ret)
			return ret;

		dchip->sels[i].bank = bank;
	}

	nand_set_flash_node(&dchip->chip, chip_np);

	/*
	 * The first HX3-4sPro image must not create a flash BBT or expose
	 * writable MTD.  A later, separately reviewed change may opt in to
	 * writes with the explicit "zte,allow-writes" property.
	 */
	if (of_property_read_bool(chip_np, "read-only") ||
	    !of_property_read_bool(chip_np, "zte,allow-writes"))
		dchip->chip.options |= NAND_ROM | NAND_SKIP_BBTSCAN;

	return denali_chip_init(denali, dchip);
}

static int denali_zx279131_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct denali_controller *denali;
	struct device_node *chip_np;
	bool found = false;
	u32 features, oob_skip, ecc_correction, ecc_enable;
	u32 main_size, spare_size, ecc_step, ecc_blocks;
	int ret;

	denali = devm_kzalloc(dev, sizeof(*denali), GFP_KERNEL);
	if (!denali)
		return -ENOMEM;

	denali->dev = dev;
	denali->revision = ZX279131_DENALI_REVISION;
	denali->caps = DENALI_CAP_ZX279131_ECC_COR_INFO;
	denali->oob_skip_bytes = 2;
	denali->ecc_caps = &zx279131_ecc_caps;

	denali->irq = platform_get_irq(pdev, 0);
	if (denali->irq < 0)
		return denali->irq;

	denali->reg = devm_platform_ioremap_resource_byname(pdev, "denali_reg");
	if (IS_ERR(denali->reg))
		return PTR_ERR(denali->reg);

	denali->host = devm_platform_ioremap_resource_byname(pdev, "nand_data");
	if (IS_ERR(denali->host))
		return PTR_ERR(denali->host);

	/*
	 * The original HX3-4sPro DTB has no NAND clocks or resets.  A zero
	 * clock rate makes the Denali core preserve interface timings.  The
	 * core is patched to return before attempting clock-period division.
	 */
	denali->clk_rate = 0;
	denali->clk_x_rate = 0;

	/*
	 * Snapshot firmware-programmed NAND geometry before denali_init()
	 * performs controller setup and may overwrite these registers.
	 * These are read-only MMIO reads; no NAND command or register write.
	 */
	features = ioread32(denali->reg + FEATURES);
	oob_skip = ioread32(denali->reg + SPARE_AREA_SKIP_BYTES);
	ecc_correction = ioread32(denali->reg + ECC_CORRECTION);
	ecc_enable = ioread32(denali->reg + ECC_ENABLE);
	main_size = ioread32(denali->reg + DEVICE_MAIN_AREA_SIZE);
	spare_size = ioread32(denali->reg + DEVICE_SPARE_AREA_SIZE);
	ecc_step = ioread32(denali->reg + CFG_DATA_BLOCK_SIZE);
	ecc_blocks = ioread32(denali->reg + CFG_NUM_DATA_BLOCKS);

	dev_info(dev,
		 "Denali pre-init firmware regs: FEATURES=0x%08x (ECC_MAX_ERR field=%u)\n",
		 features, (features >> 2) & 0xf);
	dev_info(dev,
		 "Denali pre-init ECC: ECC_ENABLE=0x%08x, ECC_CORRECTION=0x%08x (strength=%u, erase_threshold=%u)\n",
		 ecc_enable, ecc_correction, ecc_correction & 0x1f,
		 (ecc_correction >> 16) & 0xffff);
	dev_info(dev,
		 "Denali pre-init geometry: MAIN_AREA_SIZE=0x%08x, SPARE_AREA_SIZE=0x%08x, SPARE_SKIP_BYTES=%u, DATA_BLOCK_SIZE=%u, NUM_DATA_BLOCKS=%u\n",
		 main_size, spare_size, oob_skip, ecc_step, ecc_blocks);

	ret = denali_init(denali);
	if (ret)
		return ret;

	/*
	 * The hardware reports four banks (Revision 5.0 encoding), but the
	 * board has only Bank 0 connected.  Keep the controller's four-bank
	 * IRQ accounting while enabling R/B only for Bank 0.
	 */
	iowrite32(BIT(0), denali->reg + RB_PIN_ENABLED);
	iowrite32(0, denali->reg + CHIP_ENABLE_DONT_CARE);

	/* Start in PIO mode; enable DMA only after RAM-boot read tests. */
	denali->dma_avail = false;

	/* Original ZTE NAND parameter-table timing values.  ACC_CLKS is
	 * deliberately untouched until its original value is confirmed.
	 */
	iowrite32(0x050c, denali->reg + TWHR2_AND_WE_2_RE);
	iowrite32(0x050e, denali->reg + TCWAW_AND_ADDR_2_DATA);
	iowrite32(12, denali->reg + RE_2_WE);
	iowrite32(12, denali->reg + RE_2_RE);
	iowrite32(3, denali->reg + RDWR_EN_LO_CNT);
	iowrite32(2, denali->reg + RDWR_EN_HI_CNT);
	iowrite32(2, denali->reg + CS_SETUP_CNT);

	/* The ZTE driver writes ECC_CORRECTION=4 (Erase Threshold 0). */
	denali->ecc_erase_threshold = 0;

	for_each_child_of_node(dev->of_node, chip_np) {
		ret = denali_zx279131_chip_init(denali, chip_np);
		if (ret) {
			of_node_put(chip_np);
			goto err_remove;
		}
		found = true;
	}

	if (!found) {
		ret = -ENODEV;
		goto err_remove;
	}

	platform_set_drvdata(pdev, denali);
	dev_info(dev,
		 "ZX279131 Denali rev 5.0 initialized (PIO, Bank 0, read-only by default)\n");

	return 0;

err_remove:
	denali_remove(denali);
	return ret;
}

static void denali_zx279131_remove(struct platform_device *pdev)
{
	struct denali_controller *denali = platform_get_drvdata(pdev);

	denali_remove(denali);
}

static const struct of_device_id denali_zx279131_of_match[] = {
	{ .compatible = "zte,zx279131-denali-nand" },
	{ }
};
MODULE_DEVICE_TABLE(of, denali_zx279131_of_match);

static struct platform_driver denali_zx279131_driver = {
	.probe = denali_zx279131_probe,
	.remove = denali_zx279131_remove,
	.driver = {
		.name = "denali-zx279131",
		.of_match_table = denali_zx279131_of_match,
	},
};
module_platform_driver(denali_zx279131_driver);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("OpenWrt ZX279131 bring-up");
MODULE_DESCRIPTION("ZTE ZX279131 Denali parallel NAND controller");
