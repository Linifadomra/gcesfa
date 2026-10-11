# CANM Format Specification

In place byte swapper for camera animation files (CANM / CKAN).

## Structure Specifications

### `CanmHeader` (0x8 bytes)

Camera animation header (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | 'ANDO' file identifier |
| 0x04 | `u32` | `type` | Four-character camera animation type |

---
