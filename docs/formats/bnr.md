# BNR Format Specification

Data model and reader/writer for GameCube opening banner (.bnr) files.

## References

- [https://www.gc-forever.com/yagcd/chap14.html#sec14.1](https://www.gc-forever.com/yagcd/chap14.html#sec14.1)

## Structure Specifications

### `BnrMeta`

Localized metadata block.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| - | `string` | `shortName` | Short game title (0x20 bytes) |
| - | `string` | `shortMaker` | Short developer/publisher name (0x20 bytes) |
| - | `string` | `longName` | Full game title (0x40 bytes) |
| - | `string` | `longMaker` | Full developer/publisher name (0x40 bytes) |
| - | `string` | `description` | Game description (0x80 bytes) |

---

### `BnrFile` (0x20 bytes)

Top-Level Asset Representation for .bnr files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Magic identifier 'BNR1' or 'BNR2' |
| 0x04 | `u8[28]` | `padding` | Reserved header padding (28 bytes) |
| - | `vector<u8>` | `imageData` | Tiled RGB5A3 96x32 banner image (0x1800 bytes) |
| - | `vector<BnrMeta>` | `entries` | Localized metadata entries |

---
