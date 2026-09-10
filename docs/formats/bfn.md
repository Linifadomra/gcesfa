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

### `BfnWidthEntry` (0x2 bytes)

One per-character width record

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `leftBearing` | Left offset applied before drawing the glyph |
| 0x01 | `u8` | `advance` | Horizontal advance to the next glyph |

---

### `BfnInf1Block` (0x14 bytes)

Font Info Block (0x14 bytes, padded to 0x20).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'INF1' |
| 0x04 | `u32` | `size` | Block size in bytes (32-byte aligned) |
| 0x08 | `u16` | `fontType` | Font glyph encoding (0 = 1-byte, 1 = 2-byte, 2 = Shift-JIS) |
| 0x0A | `u16` | `ascent` | Font ascent in pixels |
| 0x0C | `u16` | `descent` | Font descent in pixels |
| 0x0E | `u16` | `width` | Default glyph advance width |
| 0x10 | `u16` | `leading` | Default line spacing / leading |
| 0x12 | `u16` | `defaultCode` | Fallback default character code |

---

### `BfnWid1Block` (0xC bytes)

Font Character Width Block (0x0C bytes header + width table).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'WID1' |
| 0x04 | `u32` | `size` | Block size in bytes (32-byte aligned) |
| 0x08 | `u16` | `startCode` | First character code covered by this block |
| 0x0A | `u16` | `endCode` | Last character code covered by this block |
| - | `vector<BfnWidthEntry>` | `entries` | Width records; (size - 0x0C) / 2 of them |

---

### `BfnMap1Block` (0x10 bytes)

Font Character Map Block (0x10 bytes header + method-dependent table).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'MAP1' |
| 0x04 | `u32` | `size` | Block size in bytes (32-byte aligned) |
| 0x08 | `u16` | `mappingMethod` | Mapping method (0 = direct, 1 = Shift-JIS, 2 = index table, 3 = paired table) |
| 0x0A | `u16` | `startCode` | First character code covered by the mapping |
| 0x0C | `u16` | `endCode` | Last character code covered by the mapping |
| 0x0E | `u16` | `numEntries` | Number of entries in the mapping table |
| - | `vector<u16>` | `table` | Mapping table |

---

### `BfnGly1Block` (0x20 bytes)

Font Glyph Texture Block (0x20 bytes header + texture pages).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'GLY1' |
| 0x04 | `u32` | `size` | Block size in bytes (32-byte aligned) |
| 0x08 | `u16` | `startCode` | First glyph character code |
| 0x0A | `u16` | `endCode` | Last glyph character code |
| 0x0C | `u16` | `cellWidth` | Glyph cell width in pixels |
| 0x0E | `u16` | `cellHeight` | Glyph cell height in pixels |
| 0x10 | `u32` | `textureSize` | Byte size of one texture page |
| 0x14 | `u16` | `textureFormat` | GX texture format (such as I4, I8, IA4) |
| 0x16 | `u16` | `numRows` | Number of glyph rows per texture page |
| 0x18 | `u16` | `numColumns` | Number of glyph columns per texture page |
| 0x1A | `u16` | `textureWidth` | Texture page width in pixels |
| 0x1C | `u16` | `textureHeight` | Texture page height in pixels |
| 0x1E | `u16` | `padding` | Alignment padding |
| - | `vector<vector<u8>>` | `texturePages` | One encoded GX texture image per page |
| - | `vector<u8>` | `tail` | Bytes after the final full page |

---

### `BfnGenericBlock` (0x8 bytes)

Generic Font Block Header (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag |
| 0x04 | `u32` | `size` | Block size in bytes |
| - | `vector<u8>` | `data` | Raw block data payload |

---
