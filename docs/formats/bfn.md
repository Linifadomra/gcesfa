# BFN Format Specification

Data model and reader/writer for the Nintendo JSystem BFN (.bfn) binary font format.

## References

- [https://wiki.cloudmodding.com/zgcn/BFN](https://wiki.cloudmodding.com/zgcn/BFN)
- JSystem JUtility (JUTResFont.h, JUTFont.h, ResFONT)

## Structure Specifications

### `BfnHeader` (0x20 bytes)

Binary Font File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u64` | `magic` | Magic identifier 'FONTbfn1' (8 bytes) |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file |
| 0x10 | `u8[16]` | `padding` | Header padding to 0x20 bytes |

---

### `BfnInf1Block` (0x14 bytes)

Font Info Block (0x14 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'INF1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `fontType` | Font glyph encoding / type (0 for 1-byte, 1 for 2-byte, 2 for Shift-JIS) |
| 0x0A | `u16` | `ascent` | Font ascent in pixels |
| 0x0C | `u16` | `descent` | Font descent in pixels |
| 0x0E | `u16` | `width` | Default glyph width |
| 0x10 | `u16` | `leading` | Default line spacing / leading |
| 0x12 | `u16` | `defaultCode` | Fallback default character code |
| - | `vector<u8>` | `extra` | Additional block data payload |

---

### `BfnWid1Block` (0xC bytes)

Font Character Width Block (0x0C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'WID1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `startCode` | First character code in table |
| 0x0A | `u16` | `endCode` | Last character code in table |
| - | `vector<u8>` | `data` | Width table entries (2 bytes per character: kerning and width) |

---

### `BfnMap1Block` (0x12 bytes)

Font Character Map Block (0x12 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'MAP1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `mappingMethod` | Character mapping method (0 for direct, 1 for table, 2 for scan, 3 for UTF-16) |
| 0x0A | `u16` | `startCode` | First character code in mapping |
| 0x0C | `u16` | `endCode` | Last character code in mapping |
| 0x0E | `u16` | `numEntries` | Number of mapping entries in table |
| 0x10 | `u16` | `leading` | Alignment or leading parameter |
| - | `vector<u8>` | `data` | Character mapping table payload |

---

### `BfnGly1Block` (0x20 bytes)

Font Glyph Texture Block (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'GLY1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `startCode` | First glyph character code |
| 0x0A | `u16` | `endCode` | Last glyph character code |
| 0x0C | `u16` | `cellWidth` | Glyph cell width in pixels |
| 0x0E | `u16` | `cellHeight` | Glyph cell height in pixels |
| 0x10 | `u32` | `textureSize` | Byte size of sheet texture |
| 0x14 | `u16` | `textureFormat` | GX texture format (such as I4, I8, IA4) |
| 0x16 | `u16` | `numRows` | Number of glyph rows per texture sheet |
| 0x18 | `u16` | `numColumns` | Number of glyph columns per texture sheet |
| 0x1A | `u16` | `textureWidth` | Total texture sheet width in pixels |
| 0x1C | `u16` | `textureHeight` | Total texture sheet height in pixels |
| 0x1E | `u16` | `padding` | Alignment padding |
| - | `vector<u8>` | `data` | Raw encoded glyph texture sheets |

---

### `BfnGenericBlock` (0x8 bytes)

Generic Font Block Header (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag |
| 0x04 | `u32` | `size` | Block size in bytes |
| - | `vector<u8>` | `data` | Raw block data payload |

---

### `BfnFile` (0x20 bytes)

Top-Level Asset Representation for .bfn files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BfnHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BfnBlockItem>` | `blocks` | Font resource blocks |

---
