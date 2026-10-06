# BMD Format Specification

Data model and reader/writer for Nintendo J3D BMD and BDL 3D model formats.
@warning The J3D material table shares the bmt extension with the RhythmLib
melody table, which has no magic.

**Warning:** The J3D material table shares the bmt extension with the RhythmLib
melody table, which has no magic.

## References

- [https://wiki.cloudmodding.com/zgcn/BMD_and_BDL](https://wiki.cloudmodding.com/zgcn/BMD_and_BDL)
- JSystem J3DGraphLoader (J3DModelLoader.h, J3DModelFileData)

## Structure Specifications

### `BmdFileHeader` (0x20 bytes)

J3D 3D Model File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic1` | Magic identifier 'J3D2' (0x4A334432) |
| 0x04 | `u32` | `magic2` | Sub-type identifier 'bmd3', 'bmd2', 'bdl4', or 'bdl3' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file |
| 0x10 | `u8[16]` | `svnRevision` | SVR revision / alignment padding (16 bytes) |

---

### `BmdBlock` (0x8 bytes)

J3D Model Section Block (0x08 bytes header + payload).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag ('INF1', 'VTX1', 'JNT1', 'SHP1', 'MAT3', 'TEX1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw payload excluding 8-byte header |

---

### `BmdHierarchyNode` (0x4 bytes)

Hierarchy Scenegraph Node (0x04 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BmdHierarchyType` | `type` | Node type |
| 0x04 | `u16` | `data` | Associated data index (joint, material, or shape index) |

---

### `BmdInf1Block` (0x18 bytes)

Model Hierarchy Information Block (0x18 bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'INF1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `flags` | Hierarchy rendering flags (0: basic, 1: skinning) |
| 0x0A | `u16` | `padding` | Padding bytes (0xFFFF) |
| 0x0C | `u32` | `packetCount` | Total matrix group count in the file |
| 0x10 | `u32` | `vertexCount` | Total vertex count across all shapes |
| 0x14 | `u32` | `hierarchyOffset` | Offset to hierarchy scenegraph node stream |

---

### `BmdVertexAttributeFormat` (0x10 bytes)

Vertex Attribute Format Descriptor (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BmdGXAttr` | `attr` | Attribute type |
| 0x04 | `u32` | `compCount` | Component count |
| 0x08 | `BmdGXCompType` | `compType` | Component data type |
| 0x0C | `u8` | `compShift` | Shift for fixed-point attribute types |
| 0x0D | `u8[3]` | `padding` | Padding bytes (0xFFFFFF) |

---

### `BmdVtx1Block` (0x40 bytes)

Vertex Arrays Header Block (0x40 bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'VTX1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u32` | `formatTableOffset` | Offset to GX attribute format table |
| 0x0C | `u32` | `posOffset` | Offset to vertex position array (Vec3f[]) |
| 0x10 | `u32` | `nrmOffset` | Offset to vertex normal array (Vec3f[]) |
| 0x14 | `u32` | `nbtOffset` | Offset to NBT normal/binormal/tangent array |
| 0x18 | `u32` | `clr0Offset` | Offset to vertex color channel 0 array |
| 0x1C | `u32` | `clr1Offset` | Offset to vertex color channel 1 array |
| 0x20 | `u32` | `tex0Offset` | Offset to texture coordinate channel 0 array |
| 0x24 | `u32` | `tex1Offset` | Offset to texture coordinate channel 1 array |
| 0x28 | `u32` | `tex2Offset` | Offset to texture coordinate channel 2 array |
| 0x2C | `u32` | `tex3Offset` | Offset to texture coordinate channel 3 array |
| 0x30 | `u32` | `tex4Offset` | Offset to texture coordinate channel 4 array |
| 0x34 | `u32` | `tex5Offset` | Offset to texture coordinate channel 5 array |
| 0x38 | `u32` | `tex6Offset` | Offset to texture coordinate channel 6 array |
| 0x3C | `u32` | `tex7Offset` | Offset to texture coordinate channel 7 array |

---

### `BmdEvp1Block` (0x1C bytes)

Skinning Envelope Block (0x1C bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'EVP1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `envelopeCount` | Number of skinning envelopes |
| 0x0A | `u16` | `padding` | Padding bytes |
| 0x0C | `u32` | `weightCountOffset` | Offset to bone count per envelope array |
| 0x10 | `u32` | `jointIndexOffset` | Offset to joint index array |
| 0x14 | `u32` | `weightOffset` | Offset to skin weight float array |
| 0x18 | `u32` | `invBindMtxOffset` | Offset to inverse bind matrix table |

---

### `BmdDrw1Block` (0x14 bytes)

Draw Matrix Table Block (0x14 bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'DRW1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `matrixCount` | Total matrix entries |
| 0x0A | `u16` | `padding` | Padding bytes |
| 0x0C | `u32` | `isWeightedOffset` | Offset to weight flag array (0 = single joint, 1 = envelope) |
| 0x10 | `u32` | `matrixIndexOffset` | Offset to joint or envelope index array |

---

### `BmdJnt1Block` (0x18 bytes)

Skeletal Joint Block (0x18 bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'JNT1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `jointCount` | Number of joints in skeleton |
| 0x0A | `u16` | `padding` | Padding bytes |
| 0x0C | `u32` | `jointDataOffset` | Offset to joint transform descriptor array (0x40 bytes each) |
| 0x10 | `u32` | `indexTableOffset` | Offset to joint index remap table |
| 0x14 | `u32` | `nameTableOffset` | Offset to joint name table |

---

### `BmdJointData` (0x40 bytes)

Joint Transform Entry (0x40 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `kind` | Joint type / render flags |
| 0x02 | `u8` | `ignoreParentScale` | Scale inherit flag (SSC: 0: inherit scale, 1: ignore parent scale) |
| 0x03 | `u8` | `padding` | Padding byte |
| 0x04 | `f32` | `scaleX` | Scale X |
| 0x08 | `f32` | `scaleY` | Scale Y |
| 0x0C | `f32` | `scaleZ` | Scale Z |
| 0x10 | `s16` | `rotX` | Rotation X |
| 0x12 | `s16` | `rotY` | Rotation Y |
| 0x14 | `s16` | `rotZ` | Rotation Z |
| 0x16 | `u16` | `rotPadding` | Alignment padding |
| 0x18 | `f32` | `transX` | Translation X |
| 0x1C | `f32` | `transY` | Translation Y |
| 0x20 | `f32` | `transZ` | Translation Z |
| 0x24 | `f32` | `radius` | Bounding sphere radius |
| 0x28 | `f32` | `bbMinX` | Bounding box min X |
| 0x2C | `f32` | `bbMinY` | Bounding box min Y |
| 0x30 | `f32` | `bbMinZ` | Bounding box min Z |
| 0x34 | `f32` | `bbMaxX` | Bounding box max X |
| 0x38 | `f32` | `bbMaxY` | Bounding box max Y |
| 0x3C | `f32` | `bbMaxZ` | Bounding box max Z |

---

### `BmdShp1Block` (0x2C bytes)

Mesh Shape Geometry Block (0x2C bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'SHP1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `shapeCount` | Number of mesh shapes |
| 0x0A | `u16` | `padding` | Padding bytes |
| 0x0C | `u32` | `shapeDataOffset` | Offset to shape initialization data array (0x28 bytes each) |
| 0x10 | `u32` | `indexTableOffset` | Offset to shape index remap table |
| 0x14 | `u32` | `nameTableOffset` | Offset to shape name table |
| 0x18 | `u32` | `attribTableOffset` | Offset to vertex attribute descriptor table |
| 0x1C | `u32` | `mtxTableOffset` | Offset to matrix index table |
| 0x20 | `u32` | `displayListOffset` | Offset to display list stream |
| 0x24 | `u32` | `mtxInitDataOffset` | Offset to matrix use data table |
| 0x28 | `u32` | `packetTableOffset` | Offset to display list packet table |

---

### `BmdShapeInitData` (0x28 bytes)

Shape Initialization Entry (0x28 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BmdMatrixType` | `shapeType` | Primitive shape type / matrix evaluation mode |
| 0x04 | `u8` | `padding` | Padding byte (0xFF) |
| 0x05 | `u16` | `mtxGroupNum` | Matrix group count |
| 0x07 | `u16` | `attribOffset` | Offset into vertex attribute descriptor table |
| 0x09 | `u16` | `firstMtxData` | Index of first MatrixData entry for this shape |
| 0x0B | `u16` | `firstMtxGroup` | First matrix group index |
| 0x0D | `u16` | `padding2` | Alignment padding (0xFFFF) |
| 0x0F | `f32` | `radius` | Bounding sphere radius |
| 0x13 | `f32` | `bbMinX` | Bounding box min X |
| 0x17 | `f32` | `bbMinY` | Bounding box min Y |
| 0x1B | `f32` | `bbMinZ` | Bounding box min Z |
| 0x1F | `f32` | `bbMaxX` | Bounding box max X |
| 0x23 | `f32` | `bbMaxY` | Bounding box max Y |
| 0x27 | `f32` | `bbMaxZ` | Bounding box max Z |

---

### `BmdMatrixData` (0x8 bytes)

Shape Matrix Group Reference Data (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `useMtxIndex` | Matrix index (if single matrix) |
| 0x02 | `u16` | `useMtxCount` | Consecutive indices count into MatrixTable |
| 0x04 | `u32` | `firstUseMtxIndex` | First index in MatrixTable |

---

### `BmdPrimitiveLocation` (0x8 bytes)

Shape Primitive Location Data (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `size` | Size in bytes of primitive draw display list |
| 0x04 | `u32` | `offset` | Offset relative to SHP1 primitive data start |

---

### `BmdShapeAttribute` (0x8 bytes)

Shape Vertex Attribute Descriptor (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BmdGXAttr` | `attr` | Attribute type |
| 0x04 | `BmdGXCompType` | `compType` | Data type of index into VTX1 banks |

---

### `BmdMaterialEntry` (0x14C bytes)

Material Entry Descriptor (0x14C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `peMode` | Pixel Engine Mode (1: Opaque, 2: Alpha Test, 4: Translucent) |
| 0x01 | `u8` | `cullModeIdx` | Cull Mode Index |
| 0x02 | `u8` | `numColorChanIdx` | Num Color Channel Controls Index |
| 0x03 | `u8` | `numTexGensIdx` | Num Tex Gens Index |
| 0x04 | `u8` | `numTevStagesIdx` | Num Tev Stages Index |
| 0x05 | `u8` | `zCompLocIdx` | ZCompLoc Index |
| 0x06 | `u8` | `zModeIdx` | ZMode Index |
| 0x07 | `u8` | `ditherIdx` | Dither Index |
| 0x08 | `s16[2]` | `matColorIdx` | Material Color Indexes |
| 0x0C | `s16[4]` | `chanControlIdx` | Color Channel Control Indexes |
| 0x14 | `s16[2]` | `ambColorIdx` | Ambient Color Indexes |
| 0x18 | `s16[8]` | `lightIdx` | Light Color Indexes |
| 0x28 | `s16[8]` | `texGenIdx` | Tex Gen Info Indexes |
| 0x38 | `s16[8]` | `postTexGenIdx` | Post Tex Gen Info Indexes |
| 0x48 | `s16[10]` | `texMtxIdx` | Tex Matrix Indexes |
| 0x5C | `s16[20]` | `postTexMtxIdx` | Post Tex Matrix Indexes |
| 0x84 | `s16[8]` | `texIdx` | Texture Indexes |
| 0x94 | `s16[4]` | `tevKColorIdx` | Tev Konst Color Indexes |
| 0x9C | `u8[16]` | `tevKColorSel` | Tev Konst Color Selectors |
| 0xAC | `u8[16]` | `tevKAlphaSel` | Tev Konst Alpha Selectors |
| 0xBC | `s16[16]` | `tevOrderIdx` | Tev Order Info Indexes |
| 0xDC | `s16[4]` | `tevColorIdx` | Tev Color Indexes |
| 0xE4 | `s16[16]` | `tevStageIdx` | Tev Stage Info Indexes |
| 0x104 | `s16[16]` | `tevSwapModeIdx` | Tev Swap Modes Info Indexes |
| 0x124 | `s16[16]` | `tevSwapTableIdx` | Tev Swap Mode Tables Indexes |
| 0x144 | `s16` | `fogIdx` | Fog Info Index |
| 0x146 | `s16` | `alphaCompIdx` | Alpha Compare Index |
| 0x148 | `s16` | `blendIdx` | Blend Mode Index |
| 0x14A | `s16` | `nbtScaleIdx` | NBT Scale Index |

---

### `BmdMat3Block` (0x84 bytes)

Material Definition Block (0x84 bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'MAT3' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `materialNum` | Number of materials |
| 0x0A | `u16` | `padding` | Padding bytes (0xFFFF) |
| 0x0C | `u32` | `materialInitDataOffset` | Offset to material initialization descriptors (0x14C bytes each) |
| 0x10 | `u32` | `materialIdOffset` | Offset to material ID index remap array |
| 0x14 | `u32` | `nameTableOffset` | Offset to material name table |
| 0x18 | `u32` | `indInitDataOffset` | Offset to indirect texture setup data |
| 0x1C | `u32` | `cullModeOffset` | Offset to cull mode array |
| 0x20 | `u32` | `matColorOffset` | Offset to material color table |
| 0x24 | `u32` | `colorChanNumOffset` | Offset to color channel count table |
| 0x28 | `u32` | `colorChanInfoOffset` | Offset to color channel info table |
| 0x2C | `u32` | `ambColorOffset` | Offset to ambient color table |
| 0x30 | `u32` | `lightOffset` | Offset to light source table |
| 0x34 | `u32` | `texGenNumOffset` | Offset to texture generator count table |
| 0x38 | `u32` | `texCoordInfoOffset` | Offset to texture coordinate info table |
| 0x3C | `u32` | `texCoord2InfoOffset` | Offset to post-transform texture coordinate table |
| 0x40 | `u32` | `texMtxInfoOffset` | Offset to texture matrix descriptors |
| 0x44 | `u32` | `postTexMtxInfoOffset` | Offset to post-texture matrix descriptors |
| 0x48 | `u32` | `texNoOffset` | Offset to texture index array referencing TEX1 |
| 0x4C | `u32` | `tevOrderInfoOffset` | Offset to TEV stage order info table (0x04 bytes each) |
| 0x50 | `u32` | `tevColorOffset` | Offset to TEV register colors |
| 0x54 | `u32` | `tevKColorOffset` | Offset to TEV constant colors |
| 0x58 | `u32` | `tevStageNumOffset` | Offset to TEV active stage count table |
| 0x5C | `u32` | `tevStageInfoOffset` | Offset to TEV stage combiner info table |
| 0x60 | `u32` | `tevSwapModeInfoOffset` | Offset to TEV swap mode table |
| 0x64 | `u32` | `tevSwapModeTableOffset` | Offset to TEV swap mode mapping table |
| 0x68 | `u32` | `fogInfoOffset` | Offset to fog table |
| 0x6C | `u32` | `alphaCompInfoOffset` | Offset to alpha compare mode table |
| 0x70 | `u32` | `blendInfoOffset` | Offset to blend mode table |
| 0x74 | `u32` | `zModeInfoOffset` | Offset to depth test / Z mode table |
| 0x78 | `u32` | `zCompLocOffset` | Offset to early Z test flag table |
| 0x7C | `u32` | `ditherInfoOffset` | Offset to dither mode table |
| 0x80 | `u32` | `nbtScaleOffset` | Offset to NBT normal scaling table |

---

### `BmdTexMtxInfo` (0x64 bytes)

Material Texture Matrix Information (0x64 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `projection` | Projection type (0: Maya, 1: Standard, Matrix2x4, ...) |
| 0x01 | `u8` | `padding01` | Padding byte |
| 0x02 | `u16` | `padding02` | Padding bytes |
| 0x04 | `f32` | `centerX` | Rotation center X |
| 0x08 | `f32` | `centerY` | Rotation center Y |
| 0x0C | `f32` | `centerZ` | Rotation center Z |
| 0x10 | `f32` | `scaleS` | Scale S |
| 0x14 | `f32` | `scaleT` | Scale T |
| 0x18 | `s16` | `rot` | Rotation |
| 0x1A | `u16` | `rotPadding` | Alignment padding |
| 0x1C | `f32` | `transS` | Translation S |
| 0x20 | `f32` | `transT` | Translation T |
| 0x24 | `f32[16]` | `effectMatrix` | 4x4 effect / projection matrix |

---

### `BmdMdl3Packet` (0x8 bytes)

MDL3 FIFO Instruction Packet Descriptor (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `offset` | Relative offset to packet data |
| 0x04 | `u32` | `size` | Size in bytes of packet |

---

### `BmdMdl3SubPacketLocation` (0x10 bytes)

MDL3 Sub-Packet Offsets within Packet (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `channelColorOffset` | Channel color instructions offset |
| 0x02 | `u16` | `channelControlOffset` | Channel control instructions offset |
| 0x04 | `u16` | `textureGenOffset` | Texture generator instructions offset |
| 0x06 | `u16` | `textureOffset` | Texture instructions offset |
| 0x08 | `u16` | `tevOffset` | TEV instructions offset |
| 0x0A | `u16` | `pixelOffset` | Pixel engine instructions offset |
| 0x0C | `u32` | `padding` | Alignment padding |

---

### `BmdTex1Block` (0x14 bytes)

Texture Image Library Block (0x14 bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'TEX1' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `textureCount` | Number of textures |
| 0x0A | `u16` | `padding` | Padding bytes |
| 0x0C | `u32` | `textureHeaderOffset` | Offset to texture header descriptors (0x20 bytes each) |
| 0x10 | `u32` | `nameTableOffset` | Offset to texture name table |

---

### `BmdTextureHeader` (0x20 bytes)

Texture Image Descriptor Entry (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `format` | GX texture format (I4, I8, IA4, IA8, RGB565, RGB5A3, RGBA8, CI4, CI8, CI14X2, CMPR) |
| 0x01 | `u8` | `alphaSetting` | Alpha setting mode (0: opaque, 1: 1-bit alpha, 2: 8-bit alpha) |
| 0x02 | `u16` | `width` | Width in pixels (must be power of two up to 1024) |
| 0x04 | `u16` | `height` | Height in pixels (must be power of two up to 1024) |
| 0x06 | `u8` | `wrapS` | Horizontal wrap mode (0: Clamp, 1: Repeat, 2: Mirror) |
| 0x07 | `u8` | `wrapT` | Vertical wrap mode (0: Clamp, 1: Repeat, 2: Mirror) |
| 0x08 | `u8` | `palFormat` | Palette format for CI formats (0: IA8, 1: RGB565, 2: RGB5A3) |
| 0x09 | `u8` | `padding09` | Padding byte |
| 0x0A | `u16` | `paletteEntryNum` | Palette color count |
| 0x0C | `u32` | `paletteOffset` | Offset to palette data (relative to TEX1 block start) |
| 0x10 | `u8` | `minFilter` | Minification filter (0: Near, 1: Linear, 2-5: Mipmap) |
| 0x11 | `u8` | `magFilter` | Magnification filter (0: Near, 1: Linear) |
| 0x12 | `u8` | `minLod` | Min LOD (fixed point: val / 8.0) |
| 0x13 | `u8` | `maxLod` | Max LOD (fixed point: val / 8.0) |
| 0x14 | `u8` | `mipmapCount` | Total mipmap level count |
| 0x15 | `u8` | `padding15` | Padding byte |
| 0x16 | `s16` | `lodBias` | LOD bias (fixed point: val / 100.0) |
| 0x18 | `u32` | `imageDataOffset` | Offset to raw pixel data (relative to TEX1 block start) |

---

### `BmdMdl3Block` (0x24 bytes)

Precompiled Material Display Lists Block (0x24 bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Magic 'MDL3' |
| 0x04 | `u32` | `size` | Block size in bytes |
| 0x08 | `u16` | `materialCount` | Number of material display lists |
| 0x0A | `u16` | `padding` | Padding bytes |
| 0x0C | `u32` | `dlEntryOffset` | Offset to display list descriptors (offset, size) |
| 0x10 | `u32` | `patchInfoOffset` | Offset to material patching descriptors (0x10 bytes each) |
| 0x14 | `u32` | `mtxRegOffset` | Offset to matrix register pairs (regA, regB) |
| 0x18 | `u32` | `reservedOffset1` | Reserved offset pointer |
| 0x1C | `u32` | `reservedOffset2` | Reserved offset pointer |
| 0x20 | `u32` | `nameTableOffset` | Offset to display list name table |

---

### `BmdFile` (0x1A8 bytes)

Top-Level Asset Representation for .bmd and .bdl files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BmdFileHeader` | `header` | File header |
| 0x20 | `BmdInf1Block` | `inf1` | Parsed INF1 block header |
| 0x38 | `BmdVtx1Block` | `vtx1` | Parsed VTX1 block header |
| 0x78 | `BmdEvp1Block` | `evp1` | Parsed EVP1 block header |
| 0x94 | `BmdDrw1Block` | `drw1` | Parsed DRW1 block header |
| 0xA8 | `BmdJnt1Block` | `jnt1` | Parsed JNT1 block header |
| 0xC0 | `BmdShp1Block` | `shp1` | Parsed SHP1 block header |
| 0xEC | `BmdMat3Block` | `mat3` | Parsed MAT3 block header |
| 0x170 | `BmdTex1Block` | `tex1` | Parsed TEX1 block header |
| 0x184 | `BmdMdl3Block` | `mdl3` | Parsed MDL3 block header (BDL) |
| - | `vector<BmdJointData>` | `joints` | Joint transform data entries |
| - | `vector<BmdShapeInitData>` | `shapes` | Shape initialization entries |
| - | `vector<BmdMaterialEntry>` | `materials` | Material definitions |
| - | `vector<BmdTextureHeader>` | `textureHeaders` | Texture headers |
| - | `vector<BmdHierarchyNode>` | `hierarchy` | Scenegraph hierarchy nodes |
| - | `vector<BmdBlock>` | `blocks` | Raw section blocks |

---

### `BmdFile` (0x20 bytes)

Top-Level Asset Representation for .bmd and .bdl files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BmdFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BmdBlock>` | `blocks` | Model data blocks |

---
