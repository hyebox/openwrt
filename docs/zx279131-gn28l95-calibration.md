# ZX279131 GN28L95 calibration data discovery

## Scope of this first port

This change ports the **read-only partition discovery** approach used by
[fxfall/ZWRT](https://github.com/fxfall/ZWRT) for SG350H to the ZX279131
tree. It intentionally does not port the GN28L95 I2C programming sequence.

The helper scans these OEM MTD partition labels, in order:

1. `GN25L95_datas`
2. `parameter tags`
3. `wlan`
4. `usercfg`

For each present partition it attempts a JFFS2 mount with read-only options,
first by MTD label and then by the corresponding `mtdblock` device. It
inventories regular files and reports candidate BOSA calibration files,
including `bob_cal`, GN28L95/GN25L95 binary blobs, INI files and text LUTs.

Run:

```sh
/usr/sbin/zx279131-bosa-calib-scan
```

## Safety properties

- No MTD erase/write/ioctl operation is issued.
- JFFS2 mounts are requested with `-o ro`.
- No I2C bus is opened and no BOSA register is read or written.
- No laser/TX control is changed.
- Temporary mountpoints are unmounted on exit.

## Why this is separate from the PON MAC driver

The ZX279131 PON MAC/PLOAM implementation remains SoC-specific and is kept
in `package/kernel/zx279131-xpon`. OEM calibration storage is a board and
optical-module concern. A kernel driver should not mount JFFS2 itself.

ZWRT's `pon_calibrate.c` searches more than `GN25L95_datas`, including
`parameter tags`, `wlan` and `usercfg`. This is important because a
partition can contain only a marker such as `GN28L95_datas/bob_cal`, while
the actual BOSA image may be stored elsewhere.

## Known limitation / next step

The HX3-4sPro dump supplied for analysis contains a JFFS2 structure in
`GN25L95_datas` and a `GN28L95_datas/bob_cal` marker whose contents are
`1\n`. The dump has not established the location or format of the actual
GN28L95 calibration payload. The reader therefore reports files only; it
does not assume that the marker is a calibration image or that a GN28L95
blob can be substituted with a GN25L95 blob.

The next stage is to compare the scan output from the running stock firmware
with the OEM file-selection logic in ZWRT, then port the exact GN28L95
payload validation and register masks. Calibration application must remain
disabled until chip identity, payload identity, checksum and board routing
are verified.

## Reference implementation

- `package/zte/zte-pon-tools/src/pon_calibrate.c` in fxfall/ZWRT:
  MTD partition discovery and read-only JFFS2 mounts.
- `package/zte/zte-pon-tools/src/pon_calib_bin.c` in fxfall/ZWRT:
  GN28L95/GN25L95 binary layout, register write masks and commit sequence.

These files are reference material; the destructive I2C programming path is
not part of this initial port.


## Additional FiberHome reference

The [pbs05/fiberhome-factory](https://github.com/pbs05/fiberhome-factory)
project has now been reviewed. Its UBI/UBIFS/JFFS2 extraction, CRC validation,
and `fiberhomebdbob` parsing are useful references. Its output is an
AN758x-specific 1 MiB factory layout and must not be assumed compatible with
the ZX279131 `GN25L95_datas` partition. See
[`zx279131-fiberhome-factory-reference.md`](zx279131-fiberhome-factory-reference.md)
for the source-level findings and compatibility boundaries.
