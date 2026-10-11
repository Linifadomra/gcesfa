# RLYT Format Specification

Data model and reader/writer for the NW4R RLYT (Revolution LaYouT).

## References

- [https://mkwiiki.org/wiki/BRLYT_(File_Format)](https://mkwiiki.org/wiki/BRLYT_(File_Format))

## Structure Specifications

### `RlytFileHeader` (0x10 bytes)

File header (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `signature` | File magic, 'RLYT' |
| 0x04 | `u16` | `byteOrder` | Byte order mark, 0xFEFF in big-endian files |
| 0x06 | `u16` | `version` | Format version |
| 0x08 | `u32` | `fileSize` | File length in bytes |
| 0x0C | `u16` | `headerSize` | Header length in bytes |
| 0x0E | `u16` | `sectionNum` | Number of sections |

---

### `RlytBlock` (0x8 bytes)

Section header (0x08 bytes), the magic is lyt1, pan1, pic1 or another kind.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `kind` | Section magic |
| 0x04 | `u32` | `size` | Section length in bytes |
| - | `vector<u8>` | `data` | Raw section payload excluding the header |

---

### `RlytFile` (0x10 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `RlytFileHeader` | `header` | NW4R layout header |
| - | `vector<RlytBlock>` | `blocks` | lyt1 / pan1 / pic1 layout blocks |
| - | `string` | `sourceFile` | For debugging |

---
