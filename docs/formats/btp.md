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

J3D Animation Section Block (0x08 bytes header + payload).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag ('TPT1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw payload excluding 8-byte header |

---

### `BtpKeyframeEntry` (0x8 bytes)

Texture Pattern Keyframe Entry (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `frameCount` | Number of frames in the animation |
| 0x02 | `u16` | `firstIndexOffset` | Index of the first texture index in the texture index bank |
| 0x04 | `u16` | `unknown1` | Unknown 1 (always 0x00FF?) |
| 0x06 | `u16` | `unknown2` | Unknown 2 (always 0xFFFF?) |

---

### `BtpTpt1Block` (0x20 bytes)

Texture Pattern Keyframe Block (0x20 bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'TPT1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u8` | `loopMode` | Loop mode / flag |
| 0x09 | `u8` | `padding` | Angle multiplier (unused) |
| 0x0A | `u16` | `duration` | Animation length in frames |
| 0x0C | `u16` | `updateMatNum` | Keyframe count / number of animated materials |
| 0x0E | `u16` | `valNum` | Number of texture indices in bank |
| 0x10 | `u32` | `tableOff` | Keyframe data offset (updateMatNum * 0x08 bytes) |
| 0x14 | `u32` | `valOff` | Texture index bank offset |
| 0x18 | `u32` | `matIdOff` | Remap table offset / material ID table |
| 0x1C | `u32` | `nameTabOff` | String table offset / material name table |

---

### `BtpFile` (0x40 bytes)

Top-Level Asset Representation for .btp files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BtpFileHeader` | `header` | File header |
| 0x20 | `BtpTpt1Block` | `tpt1` | TPT1 block header |
| - | `vector<BtpKeyframeEntry>` | `keyframes` | Keyframe entries |
| - | `vector<u16>` | `textureIndices` | Texture index bank values |
| - | `vector<u16>` | `materialIds` | Material ID remap table |
| - | `vector<BtpBlock>` | `blocks` | Raw section blocks |

---

### `BtpFile` (0x20 bytes)

Top-Level Asset Representation for .btp files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BtpFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BtpBlock>` | `blocks` | Animation data blocks |

---
