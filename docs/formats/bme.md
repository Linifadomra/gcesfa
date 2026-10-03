# BME Format Specification

Byte swapper for BME (Binary Melody) files.

## References

- [https://www.lumasworkshop.com/wiki/BME_(File_Format)](https://www.lumasworkshop.com/wiki/BME_(File_Format))
- AudMePlayer.cpp

## Structure Specifications

### `BmeHeader` (0x4 bytes)

Header (0x04 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `s32` | `numEntries` | Amount N of entries |

---
