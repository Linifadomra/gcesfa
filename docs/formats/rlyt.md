# RLYT Format Specification

Data model and reader/writer for Nintendo NW4R RLYT layout format.
Used by Revolution SDK for 2D UI layout files.

## Structure Specifications

### `RlytFileHeader` (0x10 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `signature` | 'RLYT' (0x524C5954) |
| 0x04 | `u16` | `byteOrder` | 0xFEFF for big-endian |
| 0x06 | `u16` | `version` | Format version |
| 0x08 | `u32` | `fileSize` | Total file size |
| 0x0C | `u16` | `headerSize` | Header size (typically 0x14) |
| 0x0E | `u16` | `dataBlocks` | Number of data blocks |

---

### `RlytBlock` (0x8 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `kind` | FourCC block kind ('lyt1', 'pan1', 'pic1', etc.) |
| 0x04 | `u32` | `size` | Block size including 8-byte header |
| - | `vector<u8>` | `data` | Raw block payload excluding 8-byte header |

---
