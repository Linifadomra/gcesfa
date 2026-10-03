# BRS Format Specification

Byte swapper for BRS (Binary Remix Sequence) files.

## References

- [https://www.lumasworkshop.com/wiki/BRS_(File_Format)](https://www.lumasworkshop.com/wiki/BRS_(File_Format))
- AudRemixMgr.cpp

## Structure Specifications

### `BrsSequenceHeader` (0x8 bytes)

Sequence header (0x08 bytes), one per sequence.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `trackCount` | Number of tracks in the sequence |
| 0x04 | `u32` | `noteCount` | Number of keys stored per track |

---

### `BrsInstrument` (0x4 bytes)

Instrument (0x04 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `unused` | Not used |
| 0x02 | `u8` | `bank` | Bank number |
| 0x03 | `u8` | `program` | Program number |

---

### `BrsKey` (0x10 bytes)

Key (0x10 bytes), one per note of a track.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `s32` | `key` | Key, 0x00 is C-1 and 0x7F is G9, -1 means none |
| 0x04 | `s32` | `velocity` | Velocity, 0 to 127 |
| 0x08 | `s32` | `duration` | Duration in ticks |
| 0x0C | `s32` | `delay` | Delay in ticks |

---
