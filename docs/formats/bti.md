# BTI Format Specification

Data model for the .bti (Binary Texture Image) format used in GameCube JSystem titles.
All multi-byte integers in file streams are big-endian.

## References

- [http://amnoid.de/gc/bti.txt](http://amnoid.de/gc/bti.txt)
- [https://www.lumasworkshop.com/wiki/BTI_(File_Format)](https://www.lumasworkshop.com/wiki/BTI_(File_Format))

## Structure Specifications

### `BtiImage` (0x20 bytes)

Binary Texture Image Header (0x20 bytes) and Asset Container.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `imageFormat` | Texture pixel format (0x00 for I4, 0x01 for I8, 0x02 for IA4, 0x03 for IA8, 0x04 for RGB565, 0x05 for RGB5A3, 0x06 for RGBA8, 0x08 for C4, 0x09 for C8, 0x0A for C14X2, 0x0E for CMPR) |
| 0x01 | `u8` | `alphaSetting` | Alpha setting or enable flag (0 for disabled, 1 for enabled) |
| 0x02 | `u16` | `width` | Image width in pixels |
| 0x04 | `u16` | `height` | Image height in pixels |
| 0x06 | `u8` | `wrapS` | Horizontal wrap mode (0 for clamp to edge, 1 for repeat, 2 for mirrored repeat) |
| 0x07 | `u8` | `wrapT` | Vertical wrap mode (0 for clamp to edge, 1 for repeat, 2 for mirrored repeat) |
| 0x08 | `u8` | `indexTexture` | Non-zero when the texture is palette indexed |
| 0x09 | `u8` | `colorFormat` | Palette format for indexed textures (0 for IA8, 1 for RGB565, 2 for RGB5A3) |
| 0x0A | `u16` | `paletteNumEntries` | Number of palette color entries |
| 0x0C | `u32` | `paletteOffset` | Absolute file offset to palette data |
| 0x10 | `u8` | `mipmapEnabled` | Mipmap enabled flag |
| 0x11 | `u8` | `doEdgeLOD` | Edge level of detail flag |
| 0x12 | `u8` | `biasClamp` | Bias clamp flag |
| 0x13 | `u8` | `maxAnisotropy` | Maximum anisotropy setting |
| 0x14 | `u8` | `magFilter` | Magnification filter mode (0 for near, 1 for linear) |
| 0x15 | `u8` | `minFilter` | Minification filter mode (0 for near, 1 for linear, 2 for near mip near, 3 for linear mip near, 4 for near mip linear, 5 for linear mip linear) |
| 0x16 | `s8` | `minLOD` | Minimum level of detail |
| 0x17 | `s8` | `maxLOD` | Maximum level of detail |
| 0x18 | `u8` | `imageCount` | Mipmap count (total number of image levels, 1 for base image only) |
| 0x19 | `u8` | `padding` | Reserved alignment padding |
| 0x1A | `u16` | `lodBias` | Level of detail bias |
| 0x1C | `u32` | `dataOffset` | Absolute file offset to raw texture image pixel data |
| - | `vector<u8>` | `imageData` | Raw encoded texture pixel data |
| - | `vector<u8>` | `paletteData` | Palette color lookup table entries, kept big endian for the texture decoder |

---
