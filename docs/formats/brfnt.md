# BRFNT Format Specification

Data model and reader/writer for the NW4R binary font (BRFNT / RFNT) format.

## References

- [https://mkwiiki.org/wiki/BRFNT_(File_Format)](https://mkwiiki.org/wiki/BRFNT_(File_Format))

## Structure Specifications

### `RfntHeader` (0x10 bytes)

File header (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `signature` | File magic, 'RFNT' |
| 0x04 | `u16` | `byteOrder` | Byte order mark, 0xFEFF in big-endian files |
| 0x06 | `u16` | `version` | Format version |
| 0x08 | `u32` | `fileSize` | File length in bytes |
| 0x0C | `u16` | `finfOffset` | Offset to the FINF section |
| 0x0E | `u16` | `sectionNum` | Number of sections |

---

### `RfntSectionHeader` (0x8 bytes)

Section header (0x08 bytes), the magic is FINF, TGLP, CWDH or CMAP.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Section magic |
| 0x04 | `u32` | `size` | Section length in bytes |

---

### `RfntFinf` (0x20 bytes)

FINF section (0x20 bytes), general font settings.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Section magic, 'FINF' |
| 0x04 | `u32` | `size` | Section length in bytes |
| 0x08 | `u8` | `fontType` | 0 glyph, 1 NNGC texture |
| 0x09 | `u8` | `leading` | Space between lines |
| 0x0A | `u16` | `defaultGlyphIndex` | Glyph used for a missing character |
| 0x0C | `u8` | `defaultLeftSpacing` | Default left spacing |
| 0x0D | `u8` | `defaultGlyphWidth` | Default glyph width |
| 0x0E | `u8` | `defaultCharWidth` | Default character width |
| 0x0F | `u8` | `encoding` | 0 UTF-8, 1 UTF-16, 2 ShiftJIS, 3 CP1252 |
| 0x10 | `u32` | `tglpOffset` | Offset to the TGLP section |
| 0x14 | `u32` | `cwdhOffset` | Offset to the CWDH section |
| 0x18 | `u32` | `cmapOffset` | Offset to the CMAP section |

---

### `RfntTglp` (0x18 bytes)

TGLP section (0x18 bytes), the glyph sheet.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Section magic, 'TGLP' |
| 0x04 | `u32` | `size` | Section length in bytes |
| 0x08 | `u8` | `cellWidth` | Glyph cell width |
| 0x09 | `u8` | `cellHeight` | Glyph cell height |
| 0x0A | `u8` | `cellBaseline` | Glyph cell baseline |
| 0x0B | `u8` | `maxCharWidth` | Maximum character width |
| 0x0C | `u32` | `sheetSize` | Texture sheet size |
| 0x10 | `u16` | `sheetNum` | Number of texture sheets |
| 0x12 | `u16` | `sheetFormat` | Texture sheet format |
| 0x14 | `u16` | `sheetColumn` | Texture sheet column count |
| 0x16 | `u16` | `sheetRow` | Texture sheet row count |
| 0x18 | `u16` | `sheetWidth` | Texture sheet width |
| 0x1A | `u16` | `sheetHeight` | Texture sheet height |
| 0x1C | `u32` | `sheetDataOffset` | Offset to the sheet image |

---

### `RfntCwdh` (0x8 bytes)

CWDH section header (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Section magic, 'CWDH' |
| 0x04 | `u32` | `size` | Section length in bytes |
| 0x08 | `u16` | `firstGlyph` | First glyph index |
| 0x0A | `u16` | `lastGlyph` | Last glyph index |
| 0x0C | `u32` | `nextOffset` | Offset to the next CWDH section, or 0 |

---

### `RfntCmap` (0xC bytes)

CMAP section header (0x0C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Section magic, 'CMAP' |
| 0x04 | `u32` | `size` | Section length in bytes |
| 0x08 | `u16` | `codeBegin` | First character code in the map |
| 0x0A | `u16` | `codeEnd` | Last character code in the map |
| 0x0C | `u16` | `mapping` | 0 direct, 1 table, 2 scan |

---

### `BrfntFile` (0x49 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `RfntHeader` | `header` | - |
| 0x10 | `RfntFinf` | `finf` | - |
| 0x30 | `RfntTglp` | `tglp` | - |
| 0x48 | `bool` | `hasTglp` | - |
| - | `vector<vector<u8>>` | `sheets` | - |

---
