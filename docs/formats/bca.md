# BCA Format Specification

Data model and reader/writer for Nintendo J3D BCA full joint animation format.

## References

- [https://mkdd.org/wiki/BCA_(File_Format)](https://mkdd.org/wiki/BCA_(File_Format))
- JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTransformFull)

## Structure Specifications

### `BcaFileHeader` (0x20 bytes)

J3D Animation File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic1` | Magic identifier 'J3D1' (0x4A334431) |
| 0x04 | `u32` | `magic2` | Sub-type identifier 'bca1' (0x62636131) or 'bca0' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file (typically 1: 'ANF1') |
| 0x10 | `u8[16]` | `svnRevision` | SVR revision / alignment padding (16 bytes) |

---

### `BcaBlock` (0x8 bytes)

J3D Animation Section Block (0x08 bytes header + payload).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag (such as 'ANF1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw block payload excluding 8-byte header |

---

### `BcaAnf1Block` (0x24 bytes)

Full Joint Transformation Block (0x24 bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'ANF1' |
| 0x04 | `u32` | `size` | Section size |
| 0x08 | `u8` | `loopMode` | Loop mode |
| 0x09 | `u8` | `rotFrac` | Angle scale |
| 0x0A | `u16` | `duration` | Duration (in frames) |
| 0x0C | `u16` | `jointNum` | Joint / Bone count |
| 0x0E | `u16` | `scaleCount` | Scale count |
| 0x10 | `u16` | `rotCount` | Rotation count |
| 0x12 | `u16` | `transCount` | Translation count |
| 0x14 | `u32` | `jointTableOff` | Joint / Bone offset |
| 0x18 | `u32` | `scaleValOff` | Scale offset |
| 0x1C | `u32` | `rotValOff` | Rotation offset |
| 0x20 | `u32` | `transValOff` | Translation offset |

---

### `BcaFile` (0x44 bytes)

Top-Level Asset Representation for .bca files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BcaFileHeader` | `header` | File header |
| 0x20 | `BcaAnf1Block` | `anf1` | ANF1 block header |
| - | `vector<BcaJointEntry>` | `joints` | Joint animation entries |
| - | `vector<f32>` | `scaleValues` | Scale values |
| - | `vector<s16>` | `rotValues` | Rotation values |
| - | `vector<f32>` | `transValues` | Translation values |
| - | `vector<BcaBlock>` | `blocks` | Raw section blocks |

---
