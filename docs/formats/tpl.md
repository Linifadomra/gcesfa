# TPL Format Specification

Data model and reader/writer for the Nintendo TPL (Texture Palette Library)
format.

## References

- [https://mkwiiki.org/wiki/TPL_(File_Format)](https://mkwiiki.org/wiki/TPL_(File_Format))

## Structure Specifications

### `TplHeader` (0xC bytes)

File header (0x0C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `identifier` | File identifier, 0x0020AF30 |
| 0x04 | `u32` | `imageCount` | Number of images |
| 0x08 | `u32` | `imageTableOffset` | Offset to the image offset table |

---

### `TplImageDescriptor` (0x8 bytes)

Image offset table entry (0x08 bytes), one per image.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `imageHeaderOffset` | Offset to the image header |
| 0x04 | `u32` | `paletteHeaderOffset` | Offset to the palette header, or 0 |

---

### `TplPaletteHeader` (0xC bytes)

Palette header (0x0C bytes), only present for paletted formats.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `entryCount` | Palette entry count |
| 0x02 | `u8` | `unpacked` | Unpacked flag |
| 0x03 | `u8` | `padding` | Padding |
| 0x04 | `u32` | `format` | Palette format, 0 IA8, 1 RGB565, 2 RGB5A3 |
| 0x08 | `u32` | `dataOffset` | Offset to the palette data |

---

### `TplImageHeader` (0x24 bytes)

Image header (0x24 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `height` | Image height |
| 0x02 | `u16` | `width` | Image width |
| 0x04 | `u32` | `format` | Image format |
| 0x08 | `u32` | `dataOffset` | Offset to the image data |
| 0x0C | `u32` | `wrapS` | Horizontal wrap mode |
| 0x10 | `u32` | `wrapT` | Vertical wrap mode |
| 0x14 | `u32` | `minFilter` | Minification filter |
| 0x18 | `u32` | `magFilter` | Magnification filter |
| 0x1C | `f32` | `lodBias` | LOD bias |
| 0x20 | `u8` | `edgeLodEnable` | Edge LOD enable |
| 0x21 | `u8` | `minLod` | Minimum LOD |
| 0x22 | `u8` | `maxLod` | Maximum LOD |
| 0x23 | `u8` | `unpacked` | Unpacked flag |

---

### `TplImageEntry` (0x31 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `TplImageHeader` | `header` | - |
| 0x24 | `bool` | `hasPalette` | - |
| 0x25 | `TplPaletteHeader` | `paletteHeader` | - |
| - | `vector<u8>` | `imageData` | - |
| - | `vector<u8>` | `paletteData` | - |

---

### `TplFile` (0xC bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `TplHeader` | `header` | - |
| - | `vector<TplImageEntry>` | `images` | - |
| - | `vector<u8>` | `data` | Raw file bytes |

---
