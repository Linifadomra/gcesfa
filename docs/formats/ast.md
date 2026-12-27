# AST Format Specification

Reader for the Nintendo STRM / ADP (.ast) audio stream format.

## Structure Specifications

### `AstFile` (0x1A bytes)

Top-Level Asset Representation for .ast files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `format` | - |
| 0x02 | `u16` | `channels` | - |
| 0x04 | `u16` | `loopFlag` | - |
| 0x06 | `u32` | `sampleRate` | - |
| 0x0A | `u32` | `totalSamples` | - |
| 0x0E | `u32` | `loopStart` | - |
| 0x12 | `u32` | `loopEnd` | - |
| 0x16 | `u32` | `blockSize` | - |
| - | `size_t` | `blockCount` | - |
| - | `vector<Block>` | `blocks` | - |
| - | `vector<u8>` | `data` | - |

---

### `Block` (0x18 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `s16[12]` | `history` | - |
| - | `vector<u8>` | `data` | - |

---
