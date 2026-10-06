# RLAN Format Specification

Data model and reader/writer for the NW4R RLAN (Revolution Layout
AnimatioN) format.

## References

- [https://mkwiiki.org/wiki/BRLAN_(File_Format)](https://mkwiiki.org/wiki/BRLAN_(File_Format))

## Structure Specifications

### `RlanFileHeader` (0x10 bytes)

File header (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `signature` | File magic, 'RLAN' |
| 0x04 | `u16` | `byteOrder` | Byte order mark, 0xFEFF in big-endian files |
| 0x06 | `u16` | `version` | Format version |
| 0x08 | `u32` | `fileSize` | File length in bytes |
| 0x0C | `u16` | `headerSize` | Header length in bytes |
| 0x0E | `u16` | `sectionNum` | Number of sections |

---

### `RlanBlock` (0x8 bytes)

Section header (0x08 bytes), the magic is pat1, pai1 or another block kind.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `kind` | Section magic |
| 0x04 | `u32` | `size` | Section length in bytes |
| - | `vector<u8>` | `data` | Raw section payload excluding the header |

---

### `RlanFile` (0x10 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `RlanFileHeader` | `header` | NW4R layout animation header |
| - | `vector<RlanBlock>` | `blocks` | pat1 / pai1 animation blocks |

---
