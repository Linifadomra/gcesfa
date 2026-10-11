# BLO Format Specification

Data model and reader/writer for the Nintendo J2D Screen (.blo) layout format.

## References

- [https://pikmintkb.com/wiki/BLO_file](https://pikmintkb.com/wiki/BLO_file)
- [https://github.com/arookas/blojob](https://github.com/arookas/blojob)
- [https://github.com/RenolY2/pyblo2](https://github.com/RenolY2/pyblo2)
- JSystem J2DGraph specification (J2DScreen, J2DMaterialFactory, J2DPane)

## Structure Specifications

### `BloScrnHeader` (0x20 bytes)

Screen File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC identifier 'SCRN' (0x5343524E) |
| 0x04 | `u32` | `type` | Sub-type identifier 'blo1' or 'blo2' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of layout blocks in file |
| 0x10 | `u8[16]` | `padding` | Header padding to 0x20 bytes |

---

### `BloInf1Block` (0x10 bytes)

Screen Layout Info Block (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'INF1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `width` | Canvas coordinate width in pixels |
| 0x0A | `u16` | `height` | Canvas coordinate height in pixels |
| 0x0C | `u8[4]` | `color` | Default background clear color RGBA |
| - | `vector<u8>` | `extra` | Extra payload bytes |

---

### `BloResRefBlock` (0x10 bytes)

Texture or Font Resource Reference Block (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag ('TEX1' or 'FNT1') |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `count` | Number of resource string entries |
| 0x0A | `u16` | `padding` | Alignment padding |
| 0x0C | `u32` | `stringBlockOffset` | Offset to string table payload |
| - | `vector<u8>` | `data` | Resource string table payload |

---

### `BloMatInitData` (0xE8 bytes)

Material Initialization Data (0xE8 bytes). Matches J2DMaterialInitData.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `materialMode` | Material rendering mode flag |
| 0x01 | `u8` | `cullModeIndex` | Index into cull mode table |
| 0x02 | `u8` | `colorChanNumIndex` | Index into color channel count table |
| 0x03 | `u8` | `texGenNumIndex` | Index into texture coordinate generator count table |
| 0x04 | `u8` | `tevStageNumIndex` | Index into TEV stage count table |
| 0x05 | `u8` | `ditherIndex` | Index into dither flag table |
| 0x06 | `u8` | `materialAlphaCalc` | Alpha calculation mode |
| 0x07 | `u8` | `reserved07` | Reserved alignment byte |
| 0x08 | `u16[2]` | `matColorIndices` | Material color indices |
| 0x0C | `u16[4]` | `colorChanIndices` | Color channel info indices |
| 0x14 | `u16[8]` | `texCoordIndices` | TexCoord generator indices |
| 0x24 | `u16[10]` | `texMtxIndices` | Texture matrix info indices |
| 0x38 | `u16[8]` | `texNoIndices` | Texture index mappings |
| 0x48 | `u16` | `fontNoIndex` | Font index mapping |
| 0x4A | `u16[4]` | `tevKColorIndices` | TEV constant color indices |
| 0x52 | `u8[16]` | `tevKColorSel` | TEV constant color selector registers |
| 0x62 | `u8[16]` | `tevKAlphaSel` | TEV constant alpha selector registers |
| 0x72 | `u16[16]` | `tevOrderIndices` | - |
| 0x92 | `u16[4]` | `tevColorIndices` | TEV register color indices |
| 0x9A | `u16[16]` | `tevStageIndices` | - |
| 0xBA | `u16[16]` | `tevSwapModeIndices` | - |
| 0xDA | `u16[4]` | `tevSwapModeTableIndices` | TEV swap table mapping indices |
| 0xE2 | `u16` | `alphaCompIndex` | Alpha compare table index |
| 0xE4 | `u16` | `blendIndex` | Blend mode table index |
| 0xE6 | `u16` | `reservedE6` | Reserved padding field |

---

### `BloTexMtxInfo` (0x24 bytes)

Texture Matrix Information (0x24 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `texMtxType` | Matrix type flags |
| 0x01 | `u8` | `center` | Matrix center point mode |
| 0x02 | `u16` | `padding` | Alignment padding |
| 0x04 | `f32` | `scaleX` | Horizontal scale factor |
| 0x08 | `f32` | `scaleY` | Vertical scale factor |
| 0x0C | `f32` | `rot` | Rotation angle in degrees |
| 0x10 | `f32` | `transX` | Horizontal translation offset |
| 0x14 | `f32` | `transY` | Vertical translation offset |
| 0x18 | `f32` | `centerS` | Center S texture coordinate |
| 0x1C | `f32` | `centerT` | Center T texture coordinate |
| 0x20 | `f32` | `centerW` | Center W texture coordinate |

---

### `BloMat1Block` (0x68 bytes)

Screen Material Block (0x68 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'MAT1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `materialNum` | Number of materials in block |
| 0x0A | `u16` | `padding` | Alignment padding |
| 0x0C | `u32[23]` | `offsets` | Section offset pointers table |
| - | `vector<BloMatInitData>` | `initData` | Material initialization entries |
| - | `vector<u16>` | `matIndices` | Material index list |
| - | `vector<u8>` | `resNTAB` | Resource name table (resNTAB) |
| - | `vector<u8>` | `indData` | Indirect texture data |
| - | `vector<u32>` | `cullModes` | Per-material culling mode |
| - | `vector<u8>` | `matColors` | Material color table |
| - | `vector<u8>` | `colorChanNum` | Color channel count |
| - | `vector<u8>` | `colorChanInfo` | Color channel control |
| - | `vector<u8>` | `texGenNum` | Texture generator count |
| - | `vector<u8>` | `texCoordInfo` | Texture coordinate info |
| - | `vector<BloTexMtxInfo>` | `texMtxInfo` | Texture matrix info |
| - | `vector<u16>` | `texNumbers` | Texture index list |
| - | `vector<u16>` | `fontNumbers` | Font index list |
| - | `vector<u8>` | `tevOrderInfo` | TEV order info |
| - | `vector<s16>` | `tevColors` | TEV register colors |
| - | `vector<u8>` | `tevKColors` | TEV constant colors |
| - | `vector<u8>` | `tevStageNum` | TEV stage count |
| - | `vector<u8>` | `tevStageInfo` | TEV stage info |
| - | `vector<u8>` | `tevSwapModeInfo` | TEV swap mode info |
| - | `vector<u8>` | `tevSwapModeTableInfo` | TEV swap mode table info |
| - | `vector<u8>` | `alphaCompInfo` | Alpha compare info |
| - | `vector<u8>` | `blendInfo` | Blend mode info |
| - | `vector<u8>` | `dither` | Dither flag |
| - | `vector<u8>` | `extraPadding` | Extra alignment padding |

---

### `BloPaneInfo` (0x48 bytes)

Base Layout Pane Information (0x48 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag ('PAN2' or 'PAN1') |
| 0x04 | `u32` | `size` | Pane block size (0x48 bytes) |
| 0x08 | `u16` | `connectParent` | Connect to parent hierarchy flag |
| 0x0A | `u16` | `userFlags` | Custom user flags |
| 0x0C | `u8` | `visible` | Pane visibility flag (1 = visible, 0 = hidden) |
| 0x0D | `u8` | `basePosition` | Anchor / origin base position |
| 0x0E | `u16` | `reserved0E` | Alignment padding |
| 0x10 | `u64` | `infoTag` | 8-character ASCII identifier tag |
| 0x18 | `u64` | `userInfoTag` | 8-character user identifier tag |
| 0x20 | `f32` | `width` | Pane width in canvas pixels |
| 0x24 | `f32` | `height` | Pane height in canvas pixels |
| 0x28 | `f32` | `scaleX` | Horizontal scale factor |
| 0x2C | `f32` | `scaleY` | Vertical scale factor |
| 0x30 | `f32` | `rotateX` | X rotation angle in degrees |
| 0x34 | `f32` | `rotateY` | Y rotation angle in degrees |
| 0x38 | `f32` | `rotateZ` | Z rotation angle in degrees |
| 0x3C | `f32` | `translateX` | Horizontal translation coordinate |
| 0x40 | `f32` | `translateY` | Vertical translation coordinate |
| 0x44 | `u32` | `reserved44` | Reserved alignment field |

---

### `BloPic2Block` (0x80 bytes)

Picture Pane Block (0x80 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag ('PIC2' or 'PIC1') |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `BloPaneInfo` | `pane` | Embedded pane base header (0x48 bytes) |
| 0x50 | `u16` | `reserved00` | Reserved field |
| 0x52 | `u16` | `materialNum` | Number of bound materials |
| 0x54 | `u16` | `materialIndex` | Material index in MAT1 table |
| 0x56 | `u16` | `reserved06` | Reserved alignment field |
| 0x58 | `u16[4]` | `textureBindingIDs` | Bound texture indices |
| 0x60 | `s16[4][2]` | `cornerOffsets` | Quad vertex corner offsets |
| 0x70 | `u8[4][4]` | `cornerColors` | - |

---

### `BloTbx2Block` (0x70 bytes)

Text Box Pane Block (0x70 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag ('TBX2' or 'TBX1') |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `BloPaneInfo` | `pane` | Embedded pane base header (0x48 bytes) |
| 0x50 | `u16` | `reserved00` | Reserved field |
| 0x52 | `u16` | `reserved02` | Reserved field |
| 0x54 | `u16` | `materialNum` | Bound material index |
| 0x56 | `s16` | `charSpace` | Additional horizontal character spacing |
| 0x58 | `s16` | `lineSpace` | Additional vertical line spacing |
| 0x5A | `u16` | `fontSizeX` | Glyph rendering width |
| 0x5C | `u16` | `fontSizeY` | Glyph rendering height |
| 0x5E | `u8` | `hBind` | Horizontal text alignment (0 = left, 1 = center, 2 = right) |
| 0x5F | `u8` | `vBind` | Vertical text alignment (0 = top, 1 = center, 2 = bottom) |
| 0x60 | `u8[4]` | `charColor` | Primary text color RGBA |
| 0x64 | `u8[4]` | `gradColor` | Secondary text gradient color RGBA |
| 0x68 | `u8` | `connected` | Connected text box flag |
| 0x69 | `u8[3]` | `reserved19` | Reserved alignment padding |
| 0x6C | `u16` | `textLength` | Length of text string in bytes |
| 0x6E | `u16` | `reserved1E` | Reserved alignment padding |
| - | `vector<u8>` | `stringData` | Text string character data payload |

---

### `BloWin2Block` (0x90 bytes)

Window Pane Block (0x90 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag ('WIN2' or 'WIN1') |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `BloPaneInfo` | `pane` | Embedded pane base header (0x48 bytes) |
| 0x50 | `u32[4]` | `frameTextures` | Window border frame texture parameters |
| 0x60 | `u16[4]` | `frameMaterialIndices` | Window border frame material indices |
| 0x68 | `u8` | `wrapMode` | Frame texture wrap mode |
| 0x69 | `u8` | `reserved19` | Reserved alignment byte |
| 0x6A | `u16` | `contentX` | Window content interior X coordinate |
| 0x6C | `u16` | `contentY` | Window content interior Y coordinate |
| 0x6E | `u16` | `contentWidth` | Window content interior width |
| 0x70 | `u16` | `contentHeight` | Window content interior height |
| 0x72 | `u16` | `materialNum` | Window contents material count |
| 0x74 | `u16` | `contentsMaterialIndex` | Window interior contents material index |
| 0x76 | `u16` | `reserved26` | Reserved alignment field |
| 0x78 | `u16[4]` | `frameTextureIDs` | Window frame border texture indices |
| 0x80 | `u8[4][4]` | `cornerColors` | - |

---

### `BloGenericBlock` (0x8 bytes)

Generic Layout Block Header (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag |
| 0x04 | `u32` | `size` | Block size in bytes |
| - | `vector<u8>` | `data` | Raw block payload |

---

### `BloFile` (0x20 bytes)

Top-Level Asset Representation for .blo files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BloScrnHeader` | `header` | Screen header (0x20 bytes) |
| - | `vector<BloBlockItem>` | `blocks` | Layout element blocks |

---
