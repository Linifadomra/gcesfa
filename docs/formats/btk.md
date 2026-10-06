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

J3D Animation Section Block (0x08 bytes header + payload).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag (such as 'TTK1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw payload excluding 8-byte header |

---

### `BtkCenterCoordinate` (0xC bytes)

Center Coordinate Entry (0x0C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `f32` | `s` | Center S |
| 0x04 | `f32` | `t` | Center T |
| 0x08 | `f32` | `q` | Center Q |

---

### `BtkTextureAnimationEntry` (0x12 bytes)

Texture Coordinate SRT Animation Entry (0x12 bytes: 3 tracks for S, T, Q).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BtkTrack` | `s` | S coordinate track |
| 0x04 | `BtkTrack` | `t` | T coordinate track |
| 0x08 | `BtkTrack` | `q` | Q coordinate track |

---

### `BtkTtk1Block` (0x5C bytes)

Texture Coordinate SRT Animation Block (0x5C bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'TTK1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u8` | `loopMode` | Loop Mode |
| 0x09 | `u8` | `rotFrac` | Rotation Frac (multiplier for fixed-point decimal) |
| 0x0A | `u16` | `duration` | Duration (number of frames in the animation) |
| 0x0C | `u16` | `updateMatNum` | Keyframe Count (total number of keyframes, times 3) |
| 0x0E | `u16` | `scaleCount` | Scale Table Count |
| 0x10 | `u16` | `rotCount` | Rotation Table Count |
| 0x12 | `u16` | `transCount` | Translation Table Count |
| 0x14 | `u32` | `tableOff` | Animation Data Table Offset |
| 0x18 | `u32` | `matIdOff` | Remap Table Offset (not used at runtime) |
| 0x1C | `u32` | `nameTab1Off` | Name Table Offset (material names to bind against) |
| 0x20 | `u32` | `texMtxIdOff` | Texture Coordinate Index Table Offset |
| 0x24 | `u32` | `centerOff` | Center Coordinate Table Offset |
| 0x28 | `u32` | `scaleValOff` | Scale Table Offset |
| 0x2C | `u32` | `rotValOff` | Rotation Table Offset |
| 0x30 | `u32` | `transValOff` | Translation Table Offset |
| 0x34 | `u16` | `matNum2` | Post-matrix animated material count |
| 0x36 | `u16` | `scaleCount2` | Post-matrix scale table count |
| 0x38 | `u16` | `rotCount2` | Post-matrix rotation table count |
| 0x3A | `u16` | `transCount2` | Post-matrix translation table count |
| 0x3C | `u32` | `table2Off` | Post-matrix animation data table offset |
| 0x40 | `u32` | `matId2Off` | Post-matrix remap table offset |
| 0x44 | `u32` | `nameTab2Off` | Post-matrix name table offset |
| 0x48 | `u32` | `texMtxId2Off` | Post-matrix texture coordinate index table offset |
| 0x4C | `u32` | `center2Off` | Post-matrix center coordinate table offset |
| 0x50 | `u32` | `scaleVal2Off` | Post-matrix scale table offset |
| 0x54 | `u32` | `rotVal2Off` | Post-matrix rotation table offset |
| 0x58 | `u32` | `transVal2Off` | Post-matrix translation table offset |
| 0x5C | `BtkMatrixMode` | `texMtxCalcType` | Matrix Mode (0: Basic Mode, 1: Maya Mode) |

---

### `BtkFile` (0x7C bytes)

Top-Level Asset Representation for .btk files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BtkFileHeader` | `header` | File header |
| 0x20 | `BtkTtk1Block` | `ttk1` | TTK1 block header |
| - | `vector<BtkTextureAnimationEntry>` | `animations` | Texture SRT animation entries |
| - | `vector<BtkCenterCoordinate>` | `centers` | Material center coordinates |
| - | `vector<f32>` | `scaleValues` | Scale table values |
| - | `vector<s16>` | `rotValues` | Rotation table values |
| - | `vector<f32>` | `transValues` | Translation table values |
| - | `vector<BtkBlock>` | `blocks` | Raw section blocks |

---

### `BtkFile` (0x20 bytes)

Top-Level Asset Representation for .btk files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BtkFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BtkBlock>` | `blocks` | Animation data blocks |

---
