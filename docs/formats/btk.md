# BTK Format Specification

Data model and reader/writer for Nintendo J3D BTK texture SRT animation format.

## References

- [https://pikmintkb.com/wiki/BTK_file](https://pikmintkb.com/wiki/BTK_file)
- [https://github.com/LordNed/J3D-Model-Viewer](https://github.com/LordNed/J3D-Model-Viewer)
- JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTextureSRTKeyData)

## Structure Specifications

### `BtkFileHeader` (0x20 bytes)

J3D Animation File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic1` | Magic identifier 'J3D1' (0x4A334431) |
| 0x04 | `u32` | `magic2` | Sub-type identifier 'btk1' (0x62746B31) or 'btk0' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file (typically 1: 'TTK1') |
| 0x10 | `u8[16]` | `svnRevision` | SVR revision / alignment padding (16 bytes) |

---

### `BtkBlock` (0x8 bytes)

J3D Animation Section Block (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag (such as 'TTK1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw block payload excluding 8-byte header |

---

### `BtkFile` (0x20 bytes)

Top-Level Asset Representation for .btk files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BtkFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BtkBlock>` | `blocks` | Animation data blocks |

---
