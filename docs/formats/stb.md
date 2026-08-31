# STB Format Specification

In place byte swapper for JSystem JStudio STB script files.
All multi-byte integers in file streams are big-endian.

## References

- JSystem / JStudio / stb-data.h
- [https://pikmintkb.com/wiki/STB_file](https://pikmintkb.com/wiki/STB_file)

## Structure Specifications

### `StbTarget` (0x10 bytes)

STB target descriptor (0x10 bytes at file offset 0x10).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `char[8]` | `name` | Always (?) "jstudio" |
| 0x08 | `u16[3]` | `unknown08` | Unknown block |
| 0x0E | `u16` | `targetVersion` | JStudio target version (6 in Twilight Princess) |

---

### `StbHeader` (0x20 bytes)

STB File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `char[4]` | `signature` | Magic identifier 'STB\0' |
| 0x04 | `u16` | `byteOrder` | Byte order mark, 0xFEFF |
| 0x06 | `u16` | `version` | STB format version |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockCount` | Number of blocks following the header |
| 0x10 | `StbTarget` | `target` | Target runtime descriptor |

---

### `StbBlock` (0x8 bytes)

STB content block (0x08 byte header plus payload).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `size` | Total block size in bytes, including this header |
| 0x04 | `u32` | `type` | Block type FourCC |
| - | `vector<u8>` | `payload` | Block body after the size and type words |

---
