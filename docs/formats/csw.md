# CSW Format Specification

Byte swapper for CSW (Controller Speaker Wave) files.

## References

- [https://www.lumasworkshop.com/wiki/CSW_(File_Format)](https://www.lumasworkshop.com/wiki/CSW_(File_Format))
- SpkWave.cpp

## Structure Specifications

### `CswSoundOffsetTable` (0x8 bytes)

Sound offset table (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `fileSize` | Size of the file in bytes |
| 0x04 | `u32` | `soundCount` | Amount of sounds |

---

### `CswSoundData` (0xC bytes)

Sound data (0x0C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `waveSize` | Size of the wave data in bytes |
| 0x04 | `u32` | `loopStart` | Loop start in samples, 0xFFFF when there is no loop |
| 0x08 | `u32` | `loopEnd` | Loop end in samples, 0xFFFF when there is no loop |

---
