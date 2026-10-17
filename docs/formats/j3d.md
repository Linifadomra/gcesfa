# J3D Format Specification

Shared data structures for J3D formats.

## Structure Specifications

### `J3dKeyTrack` (0x6 bytes)

Keyframe Animation Track Descriptor (0x06 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `count` | Number of keyframes in the track |
| 0x02 | `u16` | `index` | Index of the first piece of keyframe data |
| 0x04 | `u16` | `tangentMode` | Tangent mode / type |

---

### `J3dFullTrack` (0x4 bytes)

Full-Key Joint Animation Track Descriptor (0x04 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `count` | Keyframe count |
| 0x02 | `u16` | `offset` | Index into value table |

---

### `J3dJointEntryBase` (0x24 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `TrackType` | `xScale` | Scale of the X coordinate |
| 0x04 | `TrackType` | `xRot` | Rotation of the X coordinate |
| 0x08 | `TrackType` | `xTrans` | Translation of the X coordinate |
| 0x0C | `TrackType` | `yScale` | Scale of the Y coordinate |
| 0x10 | `TrackType` | `yRot` | Rotation of the Y coordinate |
| 0x14 | `TrackType` | `yTrans` | Translation of the Y coordinate |
| 0x18 | `TrackType` | `zScale` | Scale of the Z coordinate |
| 0x1C | `TrackType` | `zRot` | Rotation of the Z coordinate |
| 0x20 | `TrackType` | `zTrans` | Translation of the Z coordinate |

---
