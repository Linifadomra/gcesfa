# TMPK Format Specification

## Structure Specifications

### `TmpkFileEntry` (0x10 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| - | `string` | `name` | - |
| - | `vector<u8>` | `data` | - |
| 0x00 | `u32` | `name_offset` | - |
| 0x04 | `u32` | `file_offset` | - |
| 0x08 | `u32` | `file_size` | - |
| 0x0C | `u32` | `padding` | - |

---

### `TmpkArchive` (0x10 bytes)

Top-Level Asset Representation for .pack archive files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | - |
| 0x04 | `u32` | `file_count` | - |
| 0x08 | `u64` | `padding` | - |
| - | `vector<TmpkFileEntry>` | `files` | - |

---
