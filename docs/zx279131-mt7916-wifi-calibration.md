# ZX279131 MT7916 Wi-Fi calibration reader

## Scope

This package adapts the read-only EEPROM extraction method in
[fxfall/ZWRT](https://github.com/fxfall/ZWRT), specifically
`package/zte/zte-wlan-caldata/src/zte-wlan-caldata.c`, for the ZX279131
target.

It supports the two layouts implemented by that reference:

1. A raw MT7916/MT7915 EEPROM image at the beginning of the `wlan` MTD
   partition (MT7916 little-endian identifier `16 79`).
2. A JFFS2 `wlan` partition containing `caldata` or
   `MT7916_EEPROM.bin`. The parser verifies JFFS2 header, dirent, inode and
   data CRCs, selects the active inode version, and reconstructs supported
   `NONE`, `ZERO`, `RTIME`, and `ZLIB` fragments.

The MTD partition is discovered by its sysfs name, not a hard-coded mtd
number. The MTD device is opened read-only. The parser does not mount the
partition read-write and does not issue MTD erase/write operations.

## Runtime firmware loading

The firmware hotplug handler responds to the MT7916 EEPROM request and
extracts exactly 4096 bytes to a temporary file under `/tmp`. It then
supplies those bytes through the kernel firmware-class `loading` and
`data` sysfs files. It does not create a persistent file or symlink under
`/lib/firmware`.

## Deliberate differences from the reference

- The ZWRT implementation's board-MAC lookup and placeholder-MAC patching
  are excluded. The extracted EEPROM remains byte-for-byte identical to the
  source payload.
- The hotplug handler uses the firmware-class sysfs fallback rather than
  creating a `/lib/firmware` symlink, avoiding an overlay write.
- The package is restricted to `TARGET_zx279131`.

## Safety and limitations

- No MTD write, erase, or ioctl operation is used.
- No Wi-Fi EEPROM contents are patched.
- The extractor validates JFFS2 structure and CRCs; this does not by itself
  prove that an extracted image is the correct board-specific RF calibration.
- The supported chip-ID check accepts MT7916/MT7915 and selected MT798x
  variants in the upstream code. The firmware handler is restricted to
  MT7916 requests.
- This is a source-only port. No compilation or device-side test is included.
