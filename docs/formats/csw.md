# CSW Format Specification

Byte swapper and parser for CSW (Controller Speaker Wave) files.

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

### `CswSoundEntry` (0x10 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `index` | - |
| 0x04 | `u32` | `waveSize` | - |
| 0x08 | `u32` | `loopStart` | - |
| 0x0C | `u32` | `loopEnd` | - |
| - | `vector<s16>` | `samples` | - |

---

### `CswFile` (0x9 bytes)

Top-Level Asset Representation for .csw files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `fileSize` | - |
| 0x04 | `int` | `sampleRate` | - |
| 0x08 | `bool` | `littleEndian` | - |
| - | `vector<CswSoundEntry>` | `sounds` | - |
| - | `vector<u8>` | `data` | - |

---
