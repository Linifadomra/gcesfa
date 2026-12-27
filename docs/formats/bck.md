# BCK Format Specification

Data model and reader/writer for Nintendo J3D BCK joint transformation animation format.

## References

- [https://github.com/LordNed/J3D-Model-Viewer](https://github.com/LordNed/J3D-Model-Viewer)
- [https://wiki.cloudmodding.com/zgcn/BCK](https://wiki.cloudmodding.com/zgcn/BCK)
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

J3D Animation Section Block (0x08 bytes header + payload).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag (such as 'ANK1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw payload excluding 8-byte header |

---

### `BckTrack` (0x6 bytes)

Animation Track Descriptor (0x06 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `count` | Number of keyframes in the track |
| 0x02 | `u16` | `index` | Index of the first piece of keyframe data |
| 0x04 | `BckTangentMode` | `tangentMode` | Mode of storing animation curve tangents |

---

### `BckAnk1Block` (0x24 bytes)

Joint Transformation Keyframe Block (0x24 bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'ANK1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u8` | `loopMode` | Loop mode |
| 0x09 | `u8` | `rotFrac` | Multiplier for fixed-point decimal |
| 0x0A | `u16` | `duration` | Number of frames in the animation |
| 0x0C | `u16` | `jointNum` | The total number of keyframes, times 3 |
| 0x0E | `u16` | `scaleCount` | Scale table count |
| 0x10 | `u16` | `rotCount` | Rotation table count |
| 0x12 | `u16` | `transCount` | Translation table count |
| 0x14 | `u32` | `jointTableOff` | Offset to animation data table |
| 0x18 | `u32` | `scaleValOff` | Offset to scale table |
| 0x1C | `u32` | `rotValOff` | Offset to rotation table |
| 0x20 | `u32` | `transValOff` | Offset to translation table |

---

### `BckKeyTable` (0x6 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `maxFrame` | - |
| 0x02 | `u16` | `offset` | - |
| 0x04 | `u16` | `type` | - |

---

### `BckJointAnimation` (0x36 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BckKeyTable[3]` | `scale` | X, Y, Z scale track keys |
| 0x12 | `BckKeyTable[3]` | `rotation` | X, Y, Z rotation track keys |
| 0x24 | `BckKeyTable[3]` | `translation` | X, Y, Z translation track keys |

---

### `BckAnimation` (0x6 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `attribute` | - |
| 0x01 | `u8` | `decShift` | - |
| 0x02 | `s16` | `frameMax` | - |
| 0x04 | `u16` | `jointNum` | - |
| - | `vector<BckJointAnimation>` | `joints` | - |
| - | `vector<f32>` | `scaleValues` | - |
| - | `vector<s16>` | `rotationValues` | - |
| - | `vector<f32>` | `translationValues` | - |

---

### `BckFile` (0x4A bytes)

Top-Level Asset Representation for .bck files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BckFileHeader` | `header` | File header |
| 0x20 | `BckAnk1Block` | `ank1` | ANK1 block header |
| - | `vector<BckJointEntry>` | `joints` | Joint animation entries |
| - | `vector<f32>` | `scaleValues` | Scale table values |
| - | `vector<s16>` | `rotValues` | Rotation table values |
| - | `vector<f32>` | `transValues` | Translation table values |
| - | `vector<BckBlock>` | `blocks` | Raw section blocks |
| - | `vector<u8>` | `seAnmData` | Sound animation data (SE) |
| 0x44 | `BckAnimation` | `animation` | Deserialized joint animation curves |

---
