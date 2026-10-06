# BMD Format Specification

Data model and reader/writer for Nintendo J3D BMD and BDL 3D model formats.

**Warning:** The J3D material table shares the bmt extension with the RhythmLib
melody table, which has no magic.

## References

- [https://wiki.cloudmodding.com/zgcn/BMD_and_BDL](https://wiki.cloudmodding.com/zgcn/BMD_and_BDL)
- JSystem J3DGraphLoader (J3DModelLoader.h, J3DModelFileData)

## Structure Specifications

### `BmdFileHeader` (0x20 bytes)

J3D 3D Model File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic1` | Magic identifier 'J3D2' (0x4A334432) |
| 0x04 | `u32` | `magic2` | Sub-type identifier 'bmd3', 'bmd2', 'bdl4', or 'bdl3' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file |
| 0x10 | `u8[16]` | `svnRevision` | SVR revision / alignment padding (16 bytes) |

---

### `BmdBlock` (0x8 bytes)

J3D Model Section Block (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag (such as 'INF1', 'VTX1', 'JNT1', 'SHP1', 'MAT3', 'TEX1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw block payload excluding 8-byte header |

---

### `BmdFile` (0x20 bytes)

Top-Level Asset Representation for .bmd and .bdl files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BmdFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BmdBlock>` | `blocks` | Model data blocks |

---
