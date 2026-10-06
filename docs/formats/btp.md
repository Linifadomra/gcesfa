# BTP Format Specification

Data model and reader/writer for Nintendo J3D BTP texture pattern animation format.

## References

- [https://wiki.cloudmodding.com/zgcn/BTP](https://wiki.cloudmodding.com/zgcn/BTP)
- JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTexPattern)

## Structure Specifications

### `BtpFileHeader` (0x20 bytes)

J3D Animation File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic1` | Magic identifier 'J3D1' (0x4A334431) |
| 0x04 | `u32` | `magic2` | Sub-type identifier 'btp1' (0x62747031) or 'btp0' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file (typically 1: 'TPT1') |
| 0x10 | `u8[16]` | `svnRevision` | SVR revision / alignment padding (16 bytes) |

---

### `BtpBlock` (0x8 bytes)

J3D Animation Section Block (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag (such as 'TPT1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw block payload excluding 8-byte header |

---

### `BtpFile` (0x20 bytes)

Top-Level Asset Representation for .btp files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BtpFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BtpBlock>` | `blocks` | Animation data blocks |

---
