# BVA Format Specification

Data model and reader/writer for Nintendo J3D BVA visibility animation format.

## References

- JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmVisibilityFull)

## Structure Specifications

### `BvaFileHeader` (0x20 bytes)

J3D Animation File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic1` | Magic identifier 'J3D1' (0x4A334431) |
| 0x04 | `u32` | `magic2` | Sub-type identifier 'bva1' (0x62766131) or 'bva0' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file (typically 1: 'VAF1') |
| 0x10 | `u8[16]` | `svnRevision` | SVR revision / alignment padding (16 bytes) |

---

### `BvaBlock` (0x8 bytes)

J3D Animation Section Block (0x08 bytes header + payload)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag ('VAF1') |
| 0x04 | `u32` | `size` | Block size including header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw payload excluding 8-byte header |

---

### `BvaTrack` (0x4 bytes)

Visibility Track Descriptor (0x04 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `count` | Number of visibility keys in track |
| 0x02 | `u16` | `offset` | Index/offset of the first visibility key |

---

### `BvaVaf1Block` (0x18 bytes)

Visibility Full Animation Block (0x18 bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'VAF1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u8` | `loopMode` | Loop mode |
| 0x09 | `u8` | `padding` | Padding |
| 0x0A | `u16` | `duration` | Animation duration in frames |
| 0x0C | `u16` | `nodeNum` | Number of animated nodes |
| 0x0E | `u16` | `valNum` | Visibility key count |
| 0x10 | `u32` | `tableOff` | Offset to track descriptors (nodeNum * 0x04 bytes: count, offset) |
| 0x14 | `u32` | `valOff` | Offset to visibility boolean state table |

---

### `BvaFile` (0x38 bytes)

Top-Level Asset Representation for .bva files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BvaFileHeader` | `header` | File header |
| 0x20 | `BvaVaf1Block` | `vaf1` | VAF1 header |
| - | `vector<BvaTrack>` | `tracks` | Visibility track descriptors |
| - | `vector<u8>` | `visibilityStates` | Visibility boolean state values |
| - | `vector<BvaBlock>` | `blocks` | Raw section blocks |

---

### `BvaFile` (0x20 bytes)

Top-Level Asset Representation for .bva files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BvaFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BvaBlock>` | `blocks` | Animation data blocks |

---
