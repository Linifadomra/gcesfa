# STB Format Specification

In place byte swapper for JSystem JStudio STB script files.
All multi-byte integers in file streams are big-endian.

## References

- JSystem / JStudio / stb-data.h
- [https://pikmintkb.com/wiki/STB_file](https://pikmintkb.com/wiki/STB_file)

## Structure Specifications

### `StbHeader` (0x20 bytes)

File header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `signature` | 'STB\0' script signature |
| 0x04 | `u16` | `byteOrderMark` | Byte order mark, 0xFEFF |
| 0x06 | `u16` | `version` | Container version (1 to 3) |
| 0x08 | `u32` | `fileSize` | Total file length in bytes |
| 0x0C | `u32` | `blockCount` | Number of top-level blocks |
| 0x10 | `char[8]` | `targetName` | Target name, "jstudio" |
| 0x18 | `u16` | `reserved18` | Reserved field at 0x18 |
| 0x1A | `u16` | `reserved1A` | Reserved field at 0x1A |
| 0x1C | `u16` | `reserved1C` | Reserved field at 0x1C |
| 0x1E | `u16` | `targetVersion` | Target version (2 to 6) |

---

### `StbFile`

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| - | `vector<u8>` | `data` | Complete file image, swapped in place |

---
