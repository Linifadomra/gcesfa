# BAS Format Specification

BAS (Binary Animation Sound) files list the sound effects to play at frames
of a BCK animation of the same name.

## References

- [https://www.lumasworkshop.com/wiki/BAS_(File_Format)](https://www.lumasworkshop.com/wiki/BAS_(File_Format))
- JSystem JAudio2 (JAUSoundAnimator.hpp)

## Structure Specifications

### `BasSound` (0x20 bytes)

Sound entry (0x20 bytes, including padding).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `soundId` | Sound ID |
| 0x04 | `f32` | `startFrame` | Start frame |
| 0x08 | `f32` | `endFrame` | End frame |
| 0x0C | `f32` | `pitch` | Pitch |
| 0x10 | `u32` | `flags` | Flags, bit 6 is use end frame |
| 0x14 | `u8` | `volume` | Volume |
| 0x15 | `u8` | `pitchFactor` | Pitch factor |
| 0x16 | `u8` | `loopCount` | Loop count |
| 0x17 | `u8` | `panning` | Panning |
| 0x18 | `u8` | `volumeFactor` | Volume factor |
| 0x19 | `u8` | `repeatInterval` | Repeat interval |
| 0x1A | `u8` | `unknown1A` | Unknown |
| 0x1B | `u8` | `padding` | Padding to align the trailing word |
| 0x1C | `u32` | `unknown1C` | Unknown |

---

### `BasFile` (0x8 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `numSounds` | Number of sound entries |
| 0x02 | `u16` | `padding` | Alignment padding |
| 0x04 | `u32` | `control` | Control / flags word |
| - | `vector<BasSound>` | `sounds` | Sound animation entries |
| - | `vector<u8>` | `tail` | Trailing bytes after the last entry |

---
