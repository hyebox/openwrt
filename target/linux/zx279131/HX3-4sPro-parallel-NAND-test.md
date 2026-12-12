# HX3-4sPro parallel NAND test profile

This profile is based on the unmodified czghzh/openwrt ZX279131 target.
The only storage-controller change is SPI-NAND to the ZX279131 Denali
parallel NAND controller. Board-specific DT data comes from the original
HX3-4sPro factory DTB and observed /proc/mtd layout.

The profile emits a FIT initramfs kernel for TFTP/RAM boot only. It does not
emit factory-ubi.bin or sysupgrade.bin.

NAND geometry: 256 MiB, 2 KiB page, 64-byte OOB, 128 KiB erase block.
ECC: BCH 4-bit per 512-byte step, with two OOB bytes skipped.
The upstream Denali PIO, ECC, and OOB code remains the data path.

The first test profile enables MTD writes but skips automatic flash-BBT
scanning/creation. Do not run mtd/ubiformat/sysupgrade write operations until
bad-block handling, ECC/OOB layout, and the board's existing BBT convention
have been verified on the running system.
