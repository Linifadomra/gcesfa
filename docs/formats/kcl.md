# KCL Format Specification

Data model and reader/writer for Nintendo KCL 3D spatial collision mesh format.

## References

- Nintendo standard KCL collision specification

## Structure Specifications

### `KclVec3` (0xC bytes)

3D Vector with Single-Precision Floats (0x0C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `f32` | `x` | X coordinate |
| 0x04 | `f32` | `y` | Y coordinate |
| 0x08 | `f32` | `z` | Z coordinate |

---

### `KclHeader` (0x38 bytes)

Spatial Collision Mesh Header (0x38 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `posDataOffset` | Offset to vertex position array relative to file start |
| 0x04 | `u32` | `nrmDataOffset` | Offset to normal vector array relative to file start |
| 0x08 | `u32` | `prismDataOffset` | Offset to collision prism array relative to file start |
| 0x0C | `u32` | `blockDataOffset` | Offset to spatial partitioning octree block array relative to file start |
| 0x10 | `f32` | `prismThickness` | Collision prism thickness margin |
| 0x14 | `KclVec3` | `minPos` | Minimum coordinate bounding corner (0x0C bytes) |
| 0x20 | `u32` | `maskX` | Octree coordinate mask for X axis |
| 0x24 | `u32` | `maskY` | Octree coordinate mask for Y axis |
| 0x28 | `u32` | `maskZ` | Octree coordinate mask for Z axis |
| 0x2C | `u32` | `shiftWidth` | Octree spatial block shift width |
| 0x30 | `u32` | `shiftX` | Octree coordinate shift factor for X |
| 0x34 | `u32` | `shiftXY` | Octree coordinate shift factor for XY |

---

### `KclPrism` (0x10 bytes)

Spatial Collision Prism (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `f32` | `length` | Prism length along face normal |
| 0x04 | `u16` | `posIndex` | Index into vertex position array |
| 0x06 | `u16` | `dirIndex` | Index into face direction normal array |
| 0x08 | `u16` | `normalAIndex` | Index into edge A boundary normal array |
| 0x0A | `u16` | `normalBIndex` | Index into edge B boundary normal array |
| 0x0C | `u16` | `normalCIndex` | Index into edge C boundary normal array |
| 0x0E | `u16` | `attribute` | Collision surface type and interaction flags |

---

### `KclFile` (0x38 bytes)

Top-Level Asset Representation for .kcl files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `KclHeader` | `header` | Collision header (0x38 bytes) |
| - | `vector<KclVec3>` | `positions` | Vertex positions |
| - | `vector<KclVec3>` | `normals` | Normal vectors |
| - | `vector<KclPrism>` | `prisms` | Collision prisms |
| - | `vector<u8>` | `spatialBlocks` | Spatial partitioning octree and leaf lists |

---
