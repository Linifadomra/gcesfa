# BRK Format Specification

Data model and reader/writer for Nintendo J3D BRK TEV color register animation format.

## References

- [https://wiki.cloudmodding.com/zgcn/BRK](https://wiki.cloudmodding.com/zgcn/BRK)
- JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTevRegKey)

## Structure Specifications

### `BrkFileHeader` (0x20 bytes)

J3D Animation File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic1` | Magic identifier 'J3D1' (0x4A334431) |
| 0x04 | `u32` | `magic2` | Sub-type identifier 'brk1' (0x62726B31) or 'brk0' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file (typically 1: 'TRK1') |
| 0x10 | `u8[16]` | `svnRevision` | SVR revision / alignment padding (16 bytes) |

---

### `BrkBlock` (0x8 bytes)

J3D Animation Section Block (0x08 bytes header + payload).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag (such as 'TRK1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw payload excluding 8-byte header |

---

### `BrkTrack` (0x6 bytes)

Animation Track Descriptor (0x06 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `count` | Number of keyframes in the track |
| 0x02 | `u16` | `index` | Index of the first piece of keyframe data |
| 0x04 | `BrkTangentMode` | `tangentMode` | Mode of storing animation curve tangents |

---

### `BrkColorAnimationEntry` (0x18 bytes)

Color Channel Animation Entry (0x18 bytes: 4 tracks for R, G, B, A).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BrkTrack` | `r` | Red track |
| 0x06 | `BrkTrack` | `g` | Green track |
| 0x0C | `BrkTrack` | `b` | Blue track |
| 0x12 | `BrkTrack` | `a` | Alpha track |

---

### `BrkTrk1Block` (0x58 bytes)

TEV Color Register Animation Block (0x58 bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'TRK1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `BrkLoopMode` | `loopMode` | Loop playback mode |
| 0x0C | `u8` | `unknown` | Unknown / unused byte |
| 0x0D | `u16` | `duration` | Animation duration in frames |
| 0x0F | `u16` | `cRegMatNum` | Register Color Table Count (animated entries) |
| 0x11 | `u16` | `kRegMatNum` | Konstant Color Table Count (animated entries) |
| 0x13 | `u16` | `cCountR` | Register Red Count |
| 0x15 | `u16` | `cCountG` | Register Green Count |
| 0x17 | `u16` | `cCountB` | Register Blue Count |
| 0x19 | `u16` | `cCountA` | Register Alpha Count |
| 0x1B | `u16` | `kCountR` | Konstant Red Count |
| 0x1D | `u16` | `kCountG` | Konstant Green Count |
| 0x1F | `u16` | `kCountB` | Konstant Blue Count |
| 0x21 | `u16` | `kCountA` | Konstant Alpha Count |
| 0x23 | `u32` | `cRegTableOff` | Register Animation Data Table Offset |
| 0x27 | `u32` | `kRegTableOff` | Konstant Animation Data Table Offset |
| 0x2B | `u32` | `cRegMatIdOff` | Register Remap Table Offset |
| 0x2F | `u32` | `kRegMatIdOff` | Konstant Remap Table Offset |
| 0x33 | `u32` | `cRegNameTabOff` | Register Name Table Offset |
| 0x37 | `u32` | `kRegNameTabOff` | Konstant Name Table Offset |
| 0x3B | `u32` | `cValROff` | Register Red Table Offset |
| 0x3F | `u32` | `cValGOff` | Register Green Table Offset |
| 0x43 | `u32` | `cValBOff` | Register Blue Table Offset |
| 0x47 | `u32` | `cValAOff` | Register Alpha Table Offset |
| 0x4B | `u32` | `kValROff` | Konstant Red Table Offset |
| 0x4F | `u32` | `kValGOff` | Konstant Green Table Offset |
| 0x53 | `u32` | `kValBOff` | Konstant Blue Table Offset |
| 0x57 | `u32` | `kValAOff` | Konstant Alpha Table Offset |

---

### `BrkFile` (0x78 bytes)

Top-Level Asset Representation for .brk files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BrkFileHeader` | `header` | File header |
| 0x20 | `BrkTrk1Block` | `trk1` | TRK1 block header |
| - | `vector<BrkColorAnimationEntry>` | `cAnimations` | Register color animation entries |
| - | `vector<BrkColorAnimationEntry>` | `kAnimations` | Konstant color animation entries |
| - | `vector<u16>` | `cRemap` | Register remap table |
| - | `vector<u16>` | `kRemap` | Konstant remap table |
| - | `vector<s16>` | `cRedValues` | Register red values |
| - | `vector<s16>` | `cGreenValues` | Register green values |
| - | `vector<s16>` | `cBlueValues` | Register blue values |
| - | `vector<s16>` | `cAlphaValues` | Register alpha values |
| - | `vector<s16>` | `kRedValues` | Konstant red values |
| - | `vector<s16>` | `kGreenValues` | Konstant green values |
| - | `vector<s16>` | `kBlueValues` | Konstant blue values |
| - | `vector<s16>` | `kAlphaValues` | Konstant alpha values |
| - | `vector<BrkBlock>` | `blocks` | Raw section blocks |

---

### `BrkFile` (0x20 bytes)

Top-Level Asset Representation for .brk files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BrkFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BrkBlock>` | `blocks` | Animation data blocks |

---
