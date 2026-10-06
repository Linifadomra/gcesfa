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

J3D Animation Section Block (0x08 bytes header + payload).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag ('PAK1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw payload excluding 8-byte header |

---

### `BpkKeyframe` (0x6 bytes)

Animation Track Keyframe Entry (0x06 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `time` | Keyframe time in frames |
| 0x02 | `s16` | `value` | Color value |
| 0x04 | `s16` | `tangent` | Tangent slope |

---

### `BpkComponentTrack` (0x6 bytes)

Component Track Descriptor (0x06 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `keyNum` | Keyframe count |
| 0x02 | `u16` | `firstKey` | Starting index |
| 0x04 | `u16` | `tangent` | Tangent type (0: linear, 1: hermite) |

---

### `BpkColorAnimationEntry` (0x18 bytes)

Material Color Animation Entry (0x18 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BpkComponentTrack` | `red` | Red component entry |
| 0x06 | `BpkComponentTrack` | `green` | Green component entry |
| 0x0C | `BpkComponentTrack` | `blue` | Blue component entry |
| 0x12 | `BpkComponentTrack` | `alpha` | Alpha component entry |

---

### `BpkPak1Block` (0x34 bytes)

Material Color Keyframe Animation Block (0x34 bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'PAK1' |
| 0x04 | `u32` | `size` | Section size |
| 0x08 | `u8` | `loopMode` | Loop mode |
| 0x09 | `u8` | `padding` | Padding bytes |
| 0x0A | `u16` | `duration` | Duration |
| 0x0C | `u16` | `updateMatNum` | Color Animation count |
| 0x0E | `u16` | `rCount` | Red key count |
| 0x10 | `u16` | `gCount` | Green key count |
| 0x12 | `u16` | `bCount` | Blue key count |
| 0x14 | `u16` | `aCount` | Alpha key count |
| 0x16 | `u32` | `tableOff` | Offset to track descriptors |
| 0x1A | `u32` | `matIdOff` | Offset to material ID index remap table |
| 0x1E | `u32` | `nameTabOff` | Offset to material name table |
| 0x22 | `u32` | `rValOff` | Offset to red values |
| 0x26 | `u32` | `gValOff` | Offset to green values |
| 0x2A | `u32` | `bValOff` | Offset to blue values |
| 0x2E | `u32` | `aValOff` | Offset to alpha values |

---

### `BpkFile` (0x54 bytes)

Top-Level Asset Representation for .bpk files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BpkFileHeader` | `header` | File header |
| 0x20 | `BpkPak1Block` | `pak1` | PAK1 block header |
| - | `vector<BpkColorAnimationEntry>` | `animations` | Color animation entries |
| - | `vector<s16>` | `rValues` | Red key values |
| - | `vector<s16>` | `gValues` | Green key values |
| - | `vector<s16>` | `bValues` | Blue key values |
| - | `vector<s16>` | `aValues` | Alpha key values |
| - | `vector<u16>` | `materialIds` | Remapped material IDs |
| - | `vector<BpkBlock>` | `blocks` | Raw section blocks |

---

### `BpkFile` (0x20 bytes)

Top-Level Asset Representation for .bpk files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BpkFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BpkBlock>` | `blocks` | Animation data blocks |

---
