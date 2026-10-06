# BRK Format Specification

Data model and reader/writer for Nintendo J3D BRK TEV color register animation format.

## References

- [https://wiki.cloudmodding.com/zgcn/BRK](https://wiki.cloudmodding.com/zgcn/BRK)
- JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTevRegKey)

## Structure Specifications

### `BrkFileHeader` (0x20 bytes)

J3D Animation File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic1` | Magic identifier 'J3D1' (0x4A334431) |
| 0x04 | `u32` | `magic2` | Sub-type identifier 'brk1' (0x62726B31) or 'brk0' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file (typically 1: 'TRK1') |
| 0x10 | `u8[16]` | `svnRevision` | SVR revision / alignment padding (16 bytes) |

---

### `BrkBlock` (0x8 bytes)

J3D Animation Section Block (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag (such as 'TRK1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw block payload excluding 8-byte header |

---

### `BrkFile` (0x20 bytes)

Top-Level Asset Representation for .brk files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BrkFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BrkBlock>` | `blocks` | Animation data blocks |

---
