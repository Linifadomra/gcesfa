# PLC Format Specification

In place byte swapper for JSystem background polygon code tables (dBgPlc).
All multi-byte integers in file streams are big-endian.

## References

- d/d_bg_plc.h, d/d_bg_pc.h

## Structure Specifications

### `PlcHeader` (0x8 bytes)

PLC File Header (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Magic identifier 'SPLC' |
| 0x04 | `u16` | `codeSize` | Entry size, always 0x14 |
| 0x06 | `u16` | `entryCount` | Number of polygon code entries |

---

### `PlcEntry` (0x14 bytes)

Polygon code entry (0x14 bytes), one per collision polygon.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `code0` | Exit, poly attributes, surface flags |
| 0x04 | `u32` | `code1` | Link number, wall and ground codes |
| 0x08 | `u32` | `code2` | Camera and path routing |
| 0x0C | `u32` | `code3` | Reserved in retail tables |
| 0x10 | `u32` | `code4` | Room, sound group, water and room info |

---

### `PlcFile` (0x8 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `PlcHeader` | `header` | Background polygon code header |
| - | `vector<PlcEntry>` | `entries` | Polygon code entries |

---
