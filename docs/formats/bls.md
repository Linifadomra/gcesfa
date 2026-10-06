# BLS Format Specification

Data model and reader/writer for Nintendo J3D BLS cluster deformation format.

## References

- [https://mkdd.org/wiki/BLS_(File_Format)](https://mkdd.org/wiki/BLS_(File_Format))
- JSystem J3DGraphLoader (J3DClusterLoader.h, J3DSkinDeform.h)

## Structure Specifications

### `BlsFileHeader` (0x20 bytes)

J3D Animation File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic1` | Magic identifier 'J3D1' (0x4A334431) |
| 0x04 | `u32` | `magic2` | Sub-type identifier 'bls1' (0x626C7331), 'bls0', or 'bls2' |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `blockNum` | Number of sections/blocks in file (typically 1: 'CLS1') |
| 0x10 | `u8[16]` | `svnRevision` | SVR revision / alignment padding (16 bytes) |

---

### `BlsBlock` (0x8 bytes)

J3D Animation Section Block (0x08 bytes header + payload).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag ('CLS1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header (32-byte aligned) |
| - | `vector<u8>` | `data` | Raw payload excluding 8-byte header |

---

### `BlsCls1Block` (0x40 bytes)

Cluster Shape Deformation Definition Block (0x40 bytes header).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | File Magic ('CLS1') |
| 0x04 | `u32` | `size` | Block size (usually 0xCDCDCDCD) |
| 0x08 | `u16` | `clusterNum` | Cluster Count (usually 1) |
| 0x0A | `u16` | `clusterKeyNum` | Cluster Key Count |
| 0x0C | `u16` | `normalBlendCount` | Normal Blend Count |
| 0x0E | `u16` | `vtxPosNum` | Vertex Position Count |
| 0x10 | `u16` | `vtxNrmNum` | Vertex Normal Count |
| 0x12 | `u16` | `padding` | 2-byte Padding |
| 0x14 | `u32` | `clusterOff` | Cluster Table Offset |
| 0x18 | `u32` | `clusterKeyOff` | Cluster Key Table Offset |
| 0x1C | `u32` | `normalBlendOff` | Normal Blend Table Offset |
| 0x20 | `u32` | `vtxPosOff` | Vertex Position Table Offset |
| 0x24 | `u32` | `vtxNrmOff` | Vertex Normal Table Offset |
| 0x28 | `u32` | `clusterNameOff` | Cluster Stringtable Offset |
| 0x2C | `u32` | `clusterKeyNameOff` | Cluster Key Stringtable Offset |
| 0x30 | `u8[16]` | `padding2` | 16-byte Padding |

---

### `BlsCluster` (0x24 bytes)

Cluster (0x24 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `f32` | `maxBlendAngle` | Maximum Blend Angle |
| 0x04 | `f32` | `minBlendAngle` | Minimum Blend Angle |
| 0x08 | `u32` | `clusterKeyAddress` | Cluster Key Address |
| 0x0C | `u8` | `flag` | Flag |
| 0x0D | `u8[3]` | `padding` | 3-byte Padding |
| 0x10 | `u16` | `clusterKeyCount` | Cluster Key Count |
| 0x12 | `u16` | `vtxPosCount` | Vertex Position Count |
| 0x14 | `u16` | `vtxNrmCount` | Vertex Normal Count |
| 0x16 | `u16` | `normalBlendCount` | Normal Blend Count |
| 0x18 | `u32` | `vtxPosIndexOff` | Vertex Position Index Offset |
| 0x1C | `u32` | `normalBlendOff` | Normal Blend Offset |
| 0x20 | `u32` | `deformerOff` | Deformer Offset (usually 0x0000) |

---

### `BlsClusterKey` (0xC bytes)

Cluster Key (0x0C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `vtxPosCount` | Vertex Position Count |
| 0x02 | `u16` | `vtxNrmCount` | Vertex Normal Count |
| 0x04 | `u32` | `vtxPosIndexOff` | Vertex Position Index Offset |
| 0x08 | `u32` | `vtxNrmIndexOff` | Vertex Normal Index Offset |

---

### `BlsNormalBlend` (0xC bytes)

Normal Blend (0x0C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `vtxNrmCount` | Vertex Normal Count |
| 0x02 | `u16` | `padding` | 2-byte Padding |
| 0x04 | `u32` | `srcVtxNrmIndexOff` | Start Vertex Normal Index Offset |
| 0x08 | `u32` | `dstVtxNrmIndexOff` | Destination Vertex Normal Index Offset |

---

### `BlsVertexPosition` (0xC bytes)

Vertex Position (0x0C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `f32` | `x` | X-Coordinate |
| 0x04 | `f32` | `y` | Y-Coordinate |
| 0x08 | `f32` | `z` | Z-Coordinate |

---

### `BlsVertexIndex` (0x2 bytes)

Vertex Index (Cluster Key) (0x02 bytes: sign bits + 13-bit index).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `raw` | Raw 16-bit packed index |

---

### `BlsFile` (0x60 bytes)

Top-Level Asset Representation for .bls files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BlsFileHeader` | `header` | File header |
| 0x20 | `BlsCls1Block` | `cls1` | CLS1 block header |
| - | `vector<BlsCluster>` | `clusters` | Cluster entries |
| - | `vector<BlsClusterKey>` | `clusterKeys` | Cluster key entries |
| - | `vector<BlsNormalBlend>` | `normalBlends` | Normal blend entries |
| - | `vector<BlsVertexPosition>` | `vtxPositions` | Vertex position coordinates |
| - | `vector<BlsVertexPosition>` | `vtxNormals` | Vertex normal vectors |
| - | `vector<BlsBlock>` | `blocks` | Raw section blocks |

---

### `BlsFile` (0x20 bytes)

Top-Level Asset Representation for .bls files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `BlsFileHeader` | `header` | File header (0x20 bytes) |
| - | `vector<BlsBlock>` | `blocks` | Animation data blocks |

---
