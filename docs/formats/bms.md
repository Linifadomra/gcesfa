# BMS Format Specification

Reader for the JAudio2 BMS sequence format.

## References

- JSystem JAudio2 (JASSeqParser.cpp, JASSeqParser.h)

## Structure Specifications

### `JasCommandInfo` (0x3 bytes)

GameCube JAS command.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `argCount` | Number of arguments |
| 0x01 | `u16` | `argTypes` | Two-bit argument types |

---

### `BmsFile`

Top-Level Asset Representation for .bms sequences.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| - | `vector<u8>` | `bytes` | Sequence byte stream |

---
