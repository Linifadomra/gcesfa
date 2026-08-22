# BUN Format Specification

Data model for the .bun and .anm bundle archive file format.
Used in Pikmin for packing assets with mock-directory paths.
All multi-byte integers in file streams are big-endian.

## References

- [https://pikmintkb.com/wiki/BUN_file](https://pikmintkb.com/wiki/BUN_file)

## Structure Specifications

### `BunHeader` (0x4 bytes)

File Header (0x04 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `fileCount` | Number of enclosed file entries |

---

### `BunItemHeader` (0xC bytes)

File Entry Fixed Sub-header (0x0C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `type` | File content indicator (0 for PCR, 1 for BTI, 2 for DCA, 3 for DCK) |
| 0x04 | `u32` | `size` | Enclosed file data size in bytes |
| 0x08 | `u32` | `nameLength` | Mock-directory path string length in bytes |

---

### `BunItem` (0x8 bytes)

Enclosed File Entry.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `type` | File content indicator (0 for PCR, 1 for BTI, 2 for DCA, 3 for DCK) |
| 0x04 | `u32` | `size` | Enclosed file data size in bytes |
| - | `string` | `name` | Mock-directory file path string |
| - | `vector<u8>` | `data` | Enclosed binary file payload |

---

### `BunArchive`

Top-Level Asset Representation for .bun and .anm files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| - | `vector<BunItem>` | `items` | List of enclosed file entries |

---
