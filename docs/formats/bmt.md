# BMT Format Specification

Byte swapper for the BMT melody table, the chord table used by the
RhythmLib.

**Warning:** The bmt extension is shared with the J3D material table, which is
a J3D2 container. This melody table has no magic.

## References

- [https://www.lumasworkshop.com/wiki/BMT_(Chords)_(File_Format)](https://www.lumasworkshop.com/wiki/BMT_(Chords)_(File_Format))
- AudMePlayer.cpp

## Structure Specifications

### `BmtHeader` (0x10 bytes)

Header (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `s32` | `melodyCount` | Melody count |
| 0x04 | `s32` | `melodyInfoOffset` | Offset to the melody information |
| 0x08 | `s32` | `melodyNamesOffset` | Offset to the melody names |
| 0x0C | `s32` | `padding` | Likely padding |

---

### `BmtMelodyInfo` (0x8 bytes)

Melody information entry (0x08 bytes), one per melody.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `unknown00` | Unknown, mostly 0x64 |
| 0x01 | `u8` | `chordVolume` | Chord volume |
| 0x02 | `u8` | `unknown02` | Unknown, always 0x40 |
| 0x03 | `u8` | `unknown03` | Unknown, mostly 0x0A |
| 0x04 | `u16` | `unknown04` | Unknown, read as a word |
| 0x06 | `u8` | `unknown06` | Unknown, mostly 0x00 |
| 0x07 | `u8` | `unknown07` | Unknown, mostly 0x00 |

---
