# BPK Format Specification

Data model and reader/writer for Nintendo J3D BPK material color animation format.

## References

- [https://mkdd.org/wiki/BPK_(File_Format)](https://mkdd.org/wiki/BPK_(File_Format))
- JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmColorKey)

## Structure Specifications

### `BpkFileHeader` (0x20 bytes)

J3D Animation File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic1` | Magic identifier 'J3D1' (0x4A334431) |
| 0x04 | `u32` | `magic2` | Sub-type identifier 'bpk1' (0x62706B31) or 'bpk0' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file (typically 1: 'PAK1') |
| 0x10 | `u8[16]` | `svnRevision` | SVR revision / alignment padding (16 bytes) |

---

### `BpkBlock` (0x8 bytes)

J3D Animation Section Block (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag (such as 'PAK1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw block payload excluding 8-byte header |

---

### `BpkFile` (0x20 bytes)

Top-Level Asset Representation for .bpk files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BpkFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BpkBlock>` | `blocks` | Animation data blocks |

---
