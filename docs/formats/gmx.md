# GMX Format Specification

Parser for GMX2 3D model format
.gmx is a format used in Wii U games (Twilight Princess HD)

## Structure Specifications

### `GmxVertex` (0x24 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `f32[3]` | `pos` | - |
| 0x0C | `f32[3]` | `norm` | - |
| 0x18 | `u8[4]` | `color` | - |
| 0x1C | `f32[2]` | `uv` | - |

---

### `GmxSubmesh` (0xC bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `stride` | - |
| 0x04 | `u32` | `vertCount` | - |
| 0x08 | `u32` | `indexCount` | - |
| - | `vector<GmxVertex>` | `vertices` | - |
| - | `vector<u16>` | `indices` | - |

---

### `GmxBlock` (0x8 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | - |
| 0x04 | `u32` | `size` | - |
| - | `vector<u8>` | `data` | - |

---

### `GmxFile` (0x8 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | - |
| 0x04 | `u32` | `headerSize` | - |
| - | `vector<GmxBlock>` | `blocks` | - |
| - | `vector<GmxSubmesh>` | `meshes` | - |

---
