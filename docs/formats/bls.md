# BLS Format Specification

Data model and reader/writer for Nintendo J3D BLS cluster deformation format.

## References

- [https://mkdd.org/wiki/BLS_(File_Format)](https://mkdd.org/wiki/BLS_(File_Format))
- JSystem J3DGraphLoader (J3DClusterLoader.h, J3DSkinDeform.h)

## Structure Specifications

### `BlsFileHeader` (0x20 bytes)

J3D Animation File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic1` | Magic identifier 'J3D1' (0x4A334431) |
| 0x04 | `u32` | `magic2` | Sub-type identifier 'bls1' (0x626C7331), 'bls0', or 'bls2' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file (typically 1: 'CLS1') |
| 0x10 | `u8[16]` | `svnRevision` | SVR revision / alignment padding (16 bytes) |

---

### `BlsBlock` (0x8 bytes)

J3D Animation Section Block (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag (such as 'CLS1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw block payload excluding 8-byte header |

---

### `BlsFile` (0x20 bytes)

Top-Level Asset Representation for .bls files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BlsFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BlsBlock>` | `blocks` | Animation data blocks |

---
