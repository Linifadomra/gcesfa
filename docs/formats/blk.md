# BLK Format Specification

Data model and reader/writer for Nintendo J3D BLK cluster animation format.

## References

- [https://mkdd.org/wiki/BLK_(File_Format)](https://mkdd.org/wiki/BLK_(File_Format))
- JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmClusterKey)

## Structure Specifications

### `BlkFileHeader` (0x20 bytes)

J3D Animation File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic1` | Magic identifier 'J3D1' (0x4A334431) |
| 0x04 | `u32` | `magic2` | Sub-type identifier 'blk1' (0x626C6B31) or 'blk0' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file (typically 1: 'CLK1') |
| 0x10 | `u8[16]` | `svnRevision` | SVR revision / alignment padding (16 bytes) |

---

### `BlkBlock` (0x8 bytes)

J3D Animation Section Block (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag (such as 'CLK1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw block payload excluding 8-byte header |

---

### `BlkFile` (0x20 bytes)

Top-Level Asset Representation for .blk files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BlkFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BlkBlock>` | `blocks` | Animation data blocks |

---
