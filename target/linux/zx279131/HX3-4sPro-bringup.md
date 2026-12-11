# HX3-4sPro / ZX279131 bring-up notes

This profile is an **experimental RAM-boot bring-up target**, not a flashable
factory or sysupgrade image.  No fixed MTD partition table is declared.

## Evidence taken from the original HX3-4sPro DTB and running system

- Root model in the original FDT: `ZTE 131G`; root compatible: `zte,131g`.
- RAM: 512 MiB at `0x80000000`.
- Original NAND compatible: `denali,denali-nand-dt`.
- Denali register window: `0x01000000 + 0x80000`.
- Host data window: `0x01080000 + 0x80000`.
- Original GIC interrupt tuple: SPI 35, level high (Linux IRQ 67).
- Original NAND node has no `clocks`, `clock-names`, or `resets`.
- Runtime NAND ID reported by the vendor driver: `0x1590da98`.
- Vendor identification string: `TC58VG1S3ETA00`.
- Controller register reads: REVISION `0x00000005`, FEATURES `0x000008d1`.

Linux 6.18 interprets the Denali Revision 5.0 value as `0x0500`. With
FEATURES N_BANKS encoding 1, the upstream revision-dependent calculation
produces four controller banks. Only Bank 0 is described for this board.

The vendor NAND geometry and ECC observations are 2048-byte page, 64-byte OOB,
128-KiB erase block, 256-MiB total, and 4-bit ECC per 512-byte step.

## First-pass driver behavior

- Force Denali Revision 5.0 and the observed 4-bit / 512-byte ECC capability.
- Use the original two register windows and original interrupt.
- Use indexed host addressing selected from the controller FEATURES register.
- Start in PIO mode; DMA remains disabled for first read tests.
- Enable R/B only for Bank 0.
- Set OOB skip to 2 bytes.
- Apply the timing values recovered from the vendor initialization path.
- Leave ACC_CLKS untouched: its original value has not yet been confirmed.
- Use the ZTE ECC_COR_INFO summary while retaining the Revision 5.0 ECC_ERR
  interrupt bit.
- Make the NAND read-only by default and skip the flash BBT scan.
- Do not declare flash partitions until the original 15-partition map is
  recovered and checked against the actual NAND.

## Explicitly unverified

1. Whether the mainline NAND ID/ONFI scan identifies this exact Toshiba part
   without an additional ID-table entry.
2. Byte-for-byte equivalence between the vendor Spare Area transfer and the
   mainline Denali OOB transfer layout.
3. ACC_CLKS and all timing fields not listed above.
4. Whether the original PON, Ethernet, PCIe and AX3000 board wiring matches the
   F7610U DTS. Those nodes are intentionally disabled in this first DTS.
5. Build success and runtime hardware behavior. This commit has not yet been
   compiled or boot-tested on the board.

## Safety

Do not remove the read-only default, add `zte,allow-writes`, add UBI or
fixed-partition definitions, or create a factory/sysupgrade image as part of
this first bring-up step. The existing F7610U/F7610M0 profiles remain unchanged.
