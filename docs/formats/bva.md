# BVA Format Specification

Data model and reader/writer for Nintendo J3D BVA visibility animation format.

## References

- [https://mkdd.org/wiki/BCA_(File_Format)](https://mkdd.org/wiki/BCA_(File_Format))
- JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmVisibilityFull)

## Structure Specifications

### `BvaFileHeader` (0x20 bytes)

J3D Animation File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic1` | Magic identifier 'J3D1' (0x4A334431) |
| 0x04 | `u32` | `magic2` | Sub-type identifier 'bva1' (0x62766131) or 'bva0' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file (typically 1: 'VAF1') |
| 0x10 | `u8[16]` | `svnRevision` | SVR revision / alignment padding (16 bytes) |

---

### `BvaBlock` (0x8 bytes)

J3D Animation Section Block (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag (such as 'VAF1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw block payload excluding 8-byte header |

---

### `BvaFile` (0x20 bytes)

Top-Level Asset Representation for .bva files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BvaFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BvaBlock>` | `blocks` | Animation data blocks |

---
