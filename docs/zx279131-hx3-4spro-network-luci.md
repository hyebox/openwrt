# ZX279131 HX3-4sPro network and LuCI integration notes

## LuCI

The ZX279131 target now includes the standard `luci` collection and the Simplified Chinese base translation in `DEFAULT_PACKAGES`.

The standard LuCI collection supplies the web interface with uHTTPd as its web server. The target's existing first-boot defaults already select `zh_cn` when LuCI is installed.

## Ethernet source already present in this target

The target already contains:

- `CONFIG_NET_VENDOR_ZTE=y`
- `CONFIG_ZX279131_ETH=y`
- `target/linux/zx279131/files-6.18/drivers/net/ethernet/zte/zx279131_eth.c`
- The combined `eth0` resource description in `zx279131.dtsi`
- An F7610 board example that enables `eth0` and supplies two reserved-memory regions

The current driver creates four Linux interfaces named `lan1` through `lan4`, and its current PHY setup assumes addresses 10 through 13. It requires:

- A combined Ethernet node with the expected PP, switch, MDIO, top-CRM, eFuse and PON resources
- A cacheable packet-buffer region of at least 0x01900000 bytes
- A descriptor/ring region of at least 0x00240000 bytes

The F7610 DTS reserves 0x01900000 bytes at 0x9cc00000 for the packet pool and 0x00300000 bytes at 0x9e500000 for rings. These are an existing board implementation, not yet proven to be the correct reserved-memory layout for HX3-4sPro.

## HX3-4sPro stock-DTB findings

The uploaded stock DTB identifies itself as model `ZTE 131G` with `compatible = "zte,131g"` and 512 MiB RAM.

Its Ethernet-related nodes show:

- PP at 0x18000000: disabled
- Switch at 0x1a000000: disabled
- MDIO at 0x14f01000 and 0x14f02000: enabled
- Four GEPHY blocks at 0x15400000 through 0x15700000: disabled
- The PON controller: enabled

This is enough to identify the hardware blocks, but it does not establish that the F7610 reserved-memory layout, PHY address mapping, port wiring, or LAN/WAN policy can be copied unchanged.

## Integration boundary

Do not enable the HX3 Ethernet node or apply the F7610 LAN/WAN board script until the HX3 port topology and memory reservation are checked against the stock firmware layout. The driver also performs PP/switch initialization and touches the PON MMIO resource during its hardware reset sequence, so its initialization must be reviewed before device-side testing.

No BOSA I2C access, optical calibration writes, PON laser/TX control, NAND writes, compilation, or device-side testing is part of this change.
