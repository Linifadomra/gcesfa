# CIT Format Specification

Byte swapper for CIT files, the chord tables used by the RhythmLib music
system.

## References

- [https://www.lumasworkshop.com/wiki/CIT_(File_Format)](https://www.lumasworkshop.com/wiki/CIT_(File_Format))
- AudChordInfo.cpp

## Structure Specifications

### `CitHeader` (0x10 bytes)

Header (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `s32` | `padding` | Padding |
| 0x04 | `char[4]` | `magic` | File magic, "CITS" |
| 0x08 | `s32` | `fileLength` | File length |
| 0x0C | `s16` | `chordCount` | Chord count |
| 0x0E | `s16` | `scaleCount` | Scale pair count |

---

### `CitScalePair` (0x8 bytes)

Scale pair (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `s32` | `scaleA` | Scale A pointer |
| 0x04 | `s32` | `scaleB` | Scale B pointer |

---
