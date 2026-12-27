# BCT Format Specification

Byte swapper and parser for BCT (Binary Controller Sound Table) files.
Super Mario Galaxy and Galaxy 2 each ship a single BCT, spktable.bct inside
AudioRes/SpkRes/SpkRes.arc. It is linked to the matching csw wave bank.

## References

- [https://www.lumasworkshop.com/wiki/BCT_(File_Format)](https://www.lumasworkshop.com/wiki/BCT_(File_Format))
- SpkTable.cpp

## Structure Specifications

### `BctHeader` (0x10 bytes)

Header (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `soundCount` | Sounds count |
| 0x04 | `u32` | `parameterTableOffset` | Offset to the parameter table |
| 0x08 | `u32` | `nameTableOffset` | Offset to the name table |
| 0x0C | `u32` | `unknown0C` | Unknown, written at runtime by SpkTable::setResource |

---

### `BctParameter` (0x8 bytes)

Parameter table entry (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `soundIndex` | Index of the sound |
| 0x02 | `u8` | `unknown02` | Unknown |
| 0x03 | `u8` | `unknown03` | Unknown |
| 0x04 | `u16` | `unknown04` | Unknown, perhaps volume |
| 0x06 | `u16` | `padding` | Padding |

---

### `BctEntry` (0x4 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `soundIndex` | - |
| 0x02 | `u16` | `unknown04` | - |
| - | `string` | `name` | - |

---

### `BctFile` (0x8 bytes)

Top-Level Asset Representation for .bct files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `parameterTableOffset` | - |
| 0x04 | `u32` | `nameTableOffset` | - |
| - | `vector<BctEntry>` | `entries` | - |
| - | `vector<u8>` | `data` | - |

---
