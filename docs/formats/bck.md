# BCK Format Specification

Data model and reader/writer for Nintendo J3D BCK joint transformation animation format.

## References

- [https://github.com/LordNed/J3D-Model-Viewer](https://github.com/LordNed/J3D-Model-Viewer)
- JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTransformKeyData)

## Structure Specifications

### `BckFileHeader` (0x20 bytes)

J3D Animation File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic1` | Magic identifier 'J3D1' (0x4A334431) |
| 0x04 | `u32` | `magic2` | Sub-type identifier 'bck1' (0x62636B31) or 'bck0' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file (typically 1: 'ANK1') |
| 0x10 | `u8[16]` | `svnRevision` | SVR revision / alignment padding (16 bytes) |

---

### `BckBlock` (0x8 bytes)

J3D Animation Section Block (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag (such as 'ANK1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw block payload excluding 8-byte header |

---

### `BckFile` (0x20 bytes)

Top-Level Asset Representation for .bck files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BckFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BckBlock>` | `blocks` | Animation data blocks |
| - | `vector<u8>` | `seAnmData` | Sound effect animation data (SE) |

---
