# BST Format Specification

In place byte swapper for the 3 JAudio2 sound tables, which a .baa archive
wraps at a hardcoded offset. (BST sound table, BSTN sound name table, BSC sequence collection)

## References

- JSystem JAudio2 (JAUSoundTable.cpp, JAUSeqCollection.cpp)
- Twilight Princess Z2AudioLib (Z2SoundInfo.cpp)

## Structure Specifications

### `BstFileHeader` (0x20 bytes)

BST and BSTN File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Magic identifier 'BST ' (0x42535420) or 'BSTN' (0x4253544E) |
| 0x04 | `u32` | `unknown04` | Unused header word, zero in every retail table |
| 0x08 | `u32` | `version` | Version word, 0x01000000 in every retail table |
| 0x0C | `u32` | `rootOffset` | Byte offset of the root record, a section count followed by one offset per section |
| 0x10 | `u32[4]` | `padding` | Alignment padding up to the root record |

---

### `BstnSectionHeader` (0x8 bytes)

BSTN Section Header (0x08 bytes), followed by one group offset per group.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `groupCount` | Number of groups in this section, zero offsets marking unused slots |
| 0x04 | `u32` | `nameOffset` | Byte offset of the section name string, absent from a BST section |

---

### `BstGroupHeader` (0x8 bytes)

BST and BSTN Group Header (0x08 bytes), followed by one item word per item.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `itemCount` | Number of item words, a name offset in a BSTN, or a type byte plus a 24 bit record offset in a BST |
| 0x04 | `u32` | `nameOffset` | Byte offset of the group name string, zero in a BST |

---

### `BstZ2SoundSeItem` (0xC bytes)

Z2Sound Sound Effect Item, item type 0x51 (0x0C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `priority` | Playback priority |
| 0x01 | `u8` | `volume` | Volume scale over 127 |
| 0x02 | `u16` | `resourceId` | Resource identifier |
| 0x04 | `u32` | `switchBits` | Audible switch bits (Z2SoundInfo::getSwBit) |
| 0x08 | `f32` | `pitchScale` | Pitch multiplier applied to the sound effect |

---

### `BstZ2SoundSeqItem` (0x4 bytes)

Z2Sound Sequence Item, item type 0x60 (0x04 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `priority` | Playback priority |
| 0x01 | `u8` | `volume` | Volume scale over 127 |
| 0x02 | `u16` | `resourceId` | Sequence resource identifier in the sequence archive |

---

### `BstJAudioSeItem` (0x6 bytes)

JAudio2 Sound Effect Item, item type 0x50 (0x06 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `priority` | Playback priority |
| 0x01 | `u8` | `volume` | Volume scale over 127 |
| 0x02 | `u16` | `audibleSwitch` | Audible switch id |
| 0x04 | `u16` | `soundSwitch` | Sound switch id |

---

### `BstJAudioBgmItem` (0x8 bytes)

JAudio2 BGM Item, item type 0x60 (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `priority` | Playback priority |
| 0x01 | `u8` | `volume` | Volume scale over 127 |
| 0x02 | `u16` | `resourceId` | BGM resource identifier |
| 0x04 | `u16` | `chordResourceId` | Chord table resource identifier |
| 0x06 | `u16` | `soundSwitch` | Sound switch id |

---

### `BstStreamItem` (0x8 bytes)

BST Stream Item, item type 0x7x (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `priority` | Playback priority |
| 0x01 | `u8` | `volume` | Volume scale over 127 |
| 0x02 | `u16` | `resourceId` | Packed pan selectors, two bits per stream channel |
| 0x04 | `u32` | `filePathOffset` | Byte offset of the stream file path string |

---

### `BscFileHeader` (0x8 bytes)

BSC File Header (0x08 bytes), followed by one table offset per category.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `s8` | `magic1` | First magic byte 'S', compared as a single byte and never reordered |
| 0x01 | `s8` | `magic2` | Second magic byte 'C', compared as a single byte and never reordered |
| 0x02 | `u16` | `numSoundCategories` | Number of sound effect categories, one table offset each |
| 0x04 | `u32` | `sectionSize` | Size of the whole collection in bytes |

---
