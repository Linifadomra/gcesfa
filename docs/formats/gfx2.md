# GFX2 Format Specification

## Structure Specifications

### `GX2Surface` (0x40 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `GX2SurfaceDim` | `dimension` | - |
| 0x04 | `u32` | `width` | - |
| 0x08 | `u32` | `height` | - |
| 0x0C | `u32` | `depth` | - |
| 0x10 | `u32` | `mip_levels` | - |
| 0x14 | `GX2SurfaceFormat` | `format` | - |
| 0x18 | `GX2AAMode` | `aa_mode` | - |
| 0x1C | `GX2SurfaceUse` | `surface_use` | - |
| 0x20 | `u32` | `image_size` | - |
| 0x24 | `u32` | `image_data_ptr` | - |
| 0x28 | `u32` | `mipmap_size` | - |
| 0x2C | `u32` | `mipmap_data_ptr` | - |
| 0x30 | `GX2TileMode` | `tile_mode` | - |
| 0x34 | `u32` | `swizzle_value` | - |
| 0x38 | `u32` | `alignment` | - |
| 0x3C | `u32` | `pitch` | - |
| - | `vector<u32>` | `mip_level_offsets` | - |

---

### `GX2Texture` (0x68 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `GX2Surface` | `surface` | - |
| 0x40 | `u32` | `view_first_mip` | - |
| 0x44 | `u32` | `view_num_mips` | - |
| 0x48 | `u32` | `view_first_slice` | - |
| 0x4C | `u32` | `view_num_slices` | - |
| 0x50 | `u32` | `comp_map` | - |
| 0x54 | `u32[5]` | `registers` | - |

---

### `Gfx2Header` (0x20 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magick` | - |
| 0x04 | `u32` | `header_size` | - |
| 0x08 | `u32` | `major_version` | - |
| 0x0C | `u32` | `minor_version` | - |
| 0x10 | `u32` | `gpu_version` | - |
| 0x14 | `u32` | `alignment_mode` | - |
| 0x18 | `u64` | `padding` | - |

---

### `Gfx2Block` (0x20 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magick` | - |
| 0x04 | `u32` | `header_size` | - |
| 0x08 | `u32` | `major_version` | - |
| 0x0C | `u32` | `minor_version` | - |
| 0x10 | `Gfx2BlockTypes` | `block_type` | - |
| 0x14 | `u32` | `data_size` | - |
| 0x18 | `u64` | `padding` | - |
| - | `std::variant<std::vector<uint8_t>, GX2Texture>` | `data` | - |

---

### `Gfx2File` (0x20 bytes)

Top-level asset representation for .gtx / .gsh (GFX2) files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `Gfx2Header` | `header` | - |
| - | `vector<Gfx2Block>` | `blocks` | - |

---
