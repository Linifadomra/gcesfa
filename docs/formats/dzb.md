# DZB Format Specification

Data model and reader/writer for Nintendo DZB 3D octree collision mesh format.

## References

- [https://wiki.cloudmodding.com/tww/DZB](https://wiki.cloudmodding.com/tww/DZB)
- JSystem / Twilight Princess collision engine (d_bg_w.h, cBgD_t)

## Structure Specifications

### `DzbVec3` (0xC bytes)

3D Vector with Single-Precision Floats (0x0C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `f32` | `x` | X coordinate |
| 0x04 | `f32` | `y` | Y coordinate |
| 0x08 | `f32` | `z` | Z coordinate |

---

### `DzbSVec3` (0x6 bytes)

3D Vector with Signed 16-Bit Integers (0x06 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `s16` | `x` | X angle or coordinate component |
| 0x02 | `s16` | `y` | Y angle or coordinate component |
| 0x04 | `s16` | `z` | Z angle or coordinate component |

---

### `DzbHeader` (0x34 bytes)

Collision Mesh Header (0x34 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `vtxCount` | Number of vertices in vertex table |
| 0x04 | `u32` | `vtxOffset` | Byte offset to vertex array |
| 0x08 | `u32` | `triCount` | Number of triangles in face table |
| 0x0C | `u32` | `triOffset` | Byte offset to triangle array |
| 0x10 | `u32` | `blkCount` | Number of spatial block entries |
| 0x14 | `u32` | `blkOffset` | Byte offset to spatial block array |
| 0x18 | `u32` | `treeCount` | Number of octree node entries |
| 0x1C | `u32` | `treeOffset` | Byte offset to octree node array |
| 0x20 | `u32` | `grpCount` | Number of collision mesh groups |
| 0x24 | `u32` | `grpOffset` | Byte offset to collision group table |
| 0x28 | `u32` | `propCount` | Number of surface property entries |
| 0x2C | `u32` | `propOffset` | Byte offset to surface property table |
| 0x30 | `u32` | `padding` | Header padding / alignment, always 0 |

---

### `DzbTriangle` (0xA bytes)

Collision Triangle Face Definition (0x0A bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `vtx0` | Vertex 0 index |
| 0x02 | `u16` | `vtx1` | Vertex 1 index |
| 0x04 | `u16` | `vtx2` | Vertex 2 index |
| 0x06 | `u16` | `propId` | Index into surface property table |
| 0x08 | `u16` | `grpId` | Index into collision group table |

---

### `DzbBlock` (0x2 bytes)

Spatial Block Entry (0x02 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `startTriIndex` | Start index in triangle face table (terminated by 0xFFFF) |

---

### `DzbTreeNode` (0x14 bytes)

Octree Spatial Partitioning Node (0x14 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `flag` | Node flag (1 = leaf node containing block index, 0 = branch node) |
| 0x02 | `u16` | `parentId` | Index of parent octree node |
| 0x04 | `u16[8]` | `id` | Eight child octree node or spatial block indices |

---

### `DzbGroup` (0x34 bytes)

Collision Group Header (0x34 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `nameOffset` | Byte offset to group name string in string pool |
| - | `string` | `name` | Resolved collision group name string |
| 0x04 | `DzbVec3` | `scale` | Group coordinate space 3D scale |
| 0x10 | `DzbSVec3` | `rotation` | Group 3D rotation angles in BAM format |
| 0x16 | `u16` | `pad` | Alignment padding before translation |
| 0x18 | `DzbVec3` | `translation` | Group world position translation |
| 0x24 | `u16` | `parent` | Index of parent group node |
| 0x26 | `u16` | `nextSibling` | Index of next sibling group node |
| 0x28 | `u16` | `firstChild` | Index of first child group node |
| 0x2A | `u16` | `roomId` | Room ID associated with this collision group |
| 0x2C | `u16` | `firstVtxIdx` | First vertex index owned by group |
| 0x2E | `u16` | `treeIdx` | Octree root node index for group |
| 0x30 | `u32` | `info` | Group metadata flags |

---

### `DzbProperty` (0x10 bytes)

Collision Surface Property Definition (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `info0` | Surface attribute bit flags (sound, material, effect, camera properties) |
| 0x04 | `u32` | `info1` | Secondary surface attribute flags |
| 0x08 | `u32` | `info2` | Additional surface configuration flags |
| 0x0C | `u32` | `passFlag` | Entity pass-through / collision filter flags |

---

### `DzbFile` (0x34 bytes)

Top-Level Asset Representation for .dzb files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `DzbHeader` | `header` | Collision file header (0x34 bytes) |
| - | `vector<DzbVec3>` | `vertices` | Vertex coordinate array |
| - | `vector<DzbTriangle>` | `triangles` | Collision triangle face array |
| - | `vector<DzbBlock>` | `blocks` | Spatial leaf block list |
| - | `vector<DzbTreeNode>` | `treeNodes` | Octree spatial hierarchy nodes |
| - | `vector<DzbGroup>` | `groups` | Collision object groups |
| - | `vector<DzbProperty>` | `properties` | Surface property attribute table |
| - | `vector<u8>` | `stringPool` | Group name string pool |

---
