# ZX279131 calibration-data handling: FiberHome Factory reference

## Reference project

Repository: https://github.com/pbs05/fiberhome-factory

The reviewed source revision is `066f670533b753115fc45cbe9d3e571532496009`.

This project is a desktop factory-image editor for FiberHome AN758x ONTs. It imports stock UBI/UBIFS, JFFS2, or unified factory images, extracts production files, validates calibration and identity fields, and emits an AN758x-specific 1 MiB factory image.

Relevant implementation:
- `src/import.rs`: UBI/UBIFS and JFFS2 parsing, node validation, CRC checks, decompression, and file reconstruction.
- `src/model.rs`: FiberHome `factory_conf` parsing, `fiberhomebdbob` validation/conversion, APONCAL validation/encoding, and MT7916 EEPROM validation.
- `README.md`: the AN758x 1 MiB factory-image ABI.

## What can be reused conceptually

1. **Container/file-system extraction:** reuse the defensive parsing approach for UBI/UBIFS and JFFS2, including bounds checks, CRC validation, and decompression, after matching the actual HX3 partition format.
2. **PON calibration validation:** treat the BDBOB header and payload as separate CRC-protected regions; reject truncated or invalid data rather than guessing offsets.
3. **Chip identification:** parse the source chip identifier and retain the identity as metadata. Do not convert or relabel a calibration payload until it is confirmed to match the physical GN28L95 module.
4. **Identity fields:** extract MAC, PON serial number, and device serial as independent fields. Do not synthesize or overwrite these values during a read-only discovery stage.
5. **Output separation:** keep extraction, validation, and any later device-specific packaging as separate stages.

## Important incompatibilities

The FiberHome Factory output layout is an AN758x/PonWrt ABI, not a universal PON calibration format:

| Offset | Size | AN758x output field |
| --- | --- | --- |
| `0x0000` | `0x0800` | APONCAL PON calibration container |
| `0x1000` | `0x1000` | MT7916 EEPROM |
| `0x2000` | 6 bytes | Base MAC |
| `0x2010` | 8 bytes | PON serial |
| `0x2020` | 32 bytes | Device serial |

The source project converts a 2 KiB `fiberhomebdbob` table into its own APONCAL container. It recognizes chip IDs for GN28L95 and UX3363, and separately validates APONCAL version, format, payload length, header CRC, and payload CRC.

Do **not** assume that:
- HX3's `GN25L95_datas` 1 MiB MTD partition is an AN758x `factory` volume;
- the HX3 JFFS2 `GN28L95_datas/bob_cal` marker is the BDBOB table;
- the FiberHome `factory_conf` field names or offsets exist on ZX279131;
- the AN758x APONCAL 2 KiB slot is the native OEM format expected by the ZX279131 GN28L95 driver;
- the AN758x output layout can be written to HX3 NAND or consumed directly by its bootloader/kernel.

The HX3 evidence currently available identifies a JFFS2 structure and a `GN28L95_datas/bob_cal` marker, but does not yet identify the actual calibration payload or its container. The marker alone is not calibration data.

## ZX279131 implementation plan

- Keep the current MTD discovery helper read-only.
- Extend it only after the actual candidate file/container is identified on the stock HX3 firmware.
- Add a dedicated parser for the observed OEM format with strict size, magic, chip-ID, and CRC validation.
- Preserve original payload bytes; report parsed metadata and hashes separately.
- Keep any future conversion/export tool offline and explicit. Do not write MTD, access BOSA I2C, or apply calibration during discovery.
- Do not import AN7581/AN7583 PON drivers or their register programming sequence into ZX279131.

## Safety boundary

This reference is used for file-system/container parsing and validation methodology only. No calibration is written, no BOSA I2C register is accessed, no optical TX/laser control is changed, and no NAND operation is performed.
