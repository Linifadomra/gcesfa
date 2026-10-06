# BLK Format Specification

Data model and reader/writer for Nintendo J3D BLK cluster animation format.

## References

- [https://mkdd.org/wiki/BLK_(File_Format)](https://mkdd.org/wiki/BLK_(File_Format))
- JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmClusterKey)

## Structure Specifications

### `BlkFileHeader` (0x20 bytes)

J3D Animation File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic1` | Magic identifier 'J3D1' (0x4A334431) |
| 0x04 | `u32` | `magic2` | Sub-type identifier 'blk1' (0x626C6B31) or 'blk0' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file (typically 1: 'CLK1') |
| 0x10 | `u8[16]` | `svnRevision` | SVR revision / alignment padding (16 bytes) |

---

### `BlkBlock` (0x8 bytes)

J3D Animation Section Block (0x08 bytes header + payload).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag ('CLK1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw payload excluding 8-byte header |

---

### `BlkClk1Block` (0x18 bytes)

Morph Cluster Keyframe Animation Block (0x18 bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'CLK1' |
| 0x04 | `u32` | `size` | Section size |
| 0x08 | `u8` | `loopMode` | Loop mode |
| 0x09 | `u8` | `padding` | Angle scale (unused) |
| 0x0A | `u16` | `duration` | Duration (in frames) |
| 0x0C | `u16` | `clusterNum` | Cluster count |
| 0x0E | `u16` | `weightNum` | Scale count |
| 0x10 | `u32` | `tableOff` | Cluster offset |
| 0x14 | `u32` | `weightOff` | Scale offset |

---

### `BlkClusterEntry` (0x6 bytes)

Cluster Entry (0x06 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `duration` | Duration |
| 0x02 | `u16` | `offset` | Offset |
| 0x04 | `u16` | `tangentType` | Tangent Type |

---

### `BlkScaleEntry` (0xC bytes)

Scale Entry (0x08 or 0x0C bytes depending on tangent type).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `frame` | Frame |
| 0x02 | `u16` | `value` | Value |
| 0x04 | `f32` | `tangentIn` | Tangent in |
| 0x08 | `f32` | `tangentOut` | Tangent out (if Tantype = 1) |

---

### `BlkFile` (0x38 bytes)

Top-Level Asset Representation for .blk files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BlkFileHeader` | `header` | File header |
| 0x20 | `BlkClk1Block` | `clk1` | CLK1 block header |
| - | `vector<BlkClusterEntry>` | `clusters` | Cluster entries |
| - | `vector<BlkScaleEntry>` | `scales` | Scale entries |
| - | `vector<BlkBlock>` | `blocks` | Raw section blocks |

---

### `BlkFile` (0x20 bytes)

Top-Level Asset Representation for .blk files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BlkFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BlkBlock>` | `blocks` | Animation data blocks |

---
