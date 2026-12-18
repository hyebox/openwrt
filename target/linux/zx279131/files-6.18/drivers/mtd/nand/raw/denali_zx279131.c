// SPDX-License-Identifier: GPL-2.0
/*
 * ZTE ZX279131 Denali parallel NAND controller front-end.
 *
 * The HX3-4sPro uses the firmware-initialized Denali 5.0 controller.
 * Keep the upstream Denali data path and ECC/OOB handling; this file only
 * supplies the SoC/board-specific resources and controller parameters.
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
	 * Keep the controller's firmware-programmed NAND timings.  The HX3
	 * device tree has no Denali clock description, so recalculating timing
	 * values from a zero clock rate would be invalid.
	 * Also skip automatic BBT creation during this initial test.
	 */
	dchip->chip.options |= NAND_KEEP_TIMINGS | NAND_SKIP_BBTSCAN;
	if (of_property_read_bool(chip_np, "read-only") ||
	    !of_property_read_bool(chip_np, "zte,allow-writes"))
		dchip->chip.options |= NAND_ROM;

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

	/* The original HX3 FDT does not describe NAND clocks or resets. */
	denali->clk_rate = 0;
	denali->clk_x_rate = 0;

	/* Record the bootloader-programmed geometry before Denali init. */
	features = ioread32(denali->reg + FEATURES);
	oob_skip = ioread32(denali->reg + SPARE_AREA_SKIP_BYTES);
	ecc_correction = ioread32(denali->reg + ECC_CORRECTION);
	ecc_enable = ioread32(denali->reg + ECC_ENABLE);
	main_size = ioread32(denali->reg + DEVICE_MAIN_AREA_SIZE);
	spare_size = ioread32(denali->reg + DEVICE_SPARE_AREA_SIZE);
	ecc_step = ioread32(denali->reg + CFG_DATA_BLOCK_SIZE);
	ecc_blocks = ioread32(denali->reg + CFG_NUM_DATA_BLOCKS);

	dev_info(dev,
		 "Denali firmware: FEATURES=0x%08x REVISION=5.0\n",
		 features);
	dev_info(dev,
		 "Denali firmware ECC: ENABLE=0x%08x CORRECTION=0x%08x\n",
		 ecc_enable, ecc_correction);
	dev_info(dev,
		 "Denali firmware geometry: MAIN=%u SPARE=%u OOB_SKIP=%u DATA_BLOCK=%u NUM_BLOCKS=%u\n",
		 main_size, spare_size, oob_skip, ecc_step, ecc_blocks);

	ret = denali_init(denali);
	if (ret)
		return ret;

	/* Only Bank 0 is wired to the HX3 NAND device. */
	iowrite32(BIT(0), denali->reg + RB_PIN_ENABLED);
	iowrite32(0, denali->reg + CHIP_ENABLE_DONT_CARE);

	/* PIO first; DMA can be enabled independently after validation. */
	denali->dma_avail = false;

	/* Timing values recovered from the original ZTE NAND initialization. */
	iowrite32(0x050c, denali->reg + TWHR2_AND_WE_2_RE);
	iowrite32(0x050e, denali->reg + TCWAW_AND_ADDR_2_DATA);
	iowrite32(12, denali->reg + RE_2_WE);
	iowrite32(12, denali->reg + RE_2_RE);
	iowrite32(3, denali->reg + RDWR_EN_LO_CNT);
	iowrite32(2, denali->reg + RDWR_EN_HI_CNT);
	iowrite32(2, denali->reg + CS_SETUP_CNT);

	/* ZTE firmware uses BCH4 with erase threshold zero. */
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
	dev_info(dev, "ZX279131 Denali initialized: PIO, Bank 0, BCH4/512\n");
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
