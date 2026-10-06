# DZS Format Specification

Data model and reader/writer for Nintendo DZS and DZR stage/room scene layout files.

## References

- [https://wiki.cloudmodding.com/tww/DZR_and_DZS](https://wiki.cloudmodding.com/tww/DZR_and_DZS)
- [https://wiki.cloudmodding.com/zgcn/List_of_Chunk_Types](https://wiki.cloudmodding.com/zgcn/List_of_Chunk_Types)
- JSystem / Twilight Princess stage engine (d_stage.h, d_stage.cpp)

## Structure Specifications

### `DzsStagEntry` (0x3C bytes)

Stage Environment and Settings Chunk Entry (0x3C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `f32` | `near_` | Camera near clipping plane distance (mNear) |
| 0x04 | `f32` | `far_` | Camera far clipping plane distance (mFar) |
| 0x08 | `u8` | `cameraType` | Stage default camera behavior type |
| 0x09 | `u8` | `stageFlags` | Stage flags (bit0 keyDisplay, bits1-5 saveTableNo, bits6-7 wolfDashType) |
| 0x0A | `u16` | `stageOptions` | Stage options (bits0-2 upButton, bits3-10 particleNo, bit12 archiveHeap, bits13-15 miniMap) |
| 0x0C | `u32` | `stageParams` | Stage parameters (bits8-15 timeH, bits16-18 stageType, bits20-27 arg0) |
| 0x10 | `u32` | `stageParams2` | Additional stage parameters (bits0-15 cullPoint, bits24-31 escapeWarp) |
| 0x14 | `u8[6]` | `reserved` | Reserved parameter field |
| 0x1A | `s16` | `gapLevel` | Stage gap level parameter |
| 0x1C | `s16` | `rangeUp` | Upper vertical range |
| 0x1E | `s16` | `rangeDown` | Lower vertical range |
| 0x20 | `f32` | `field_0x20` | Reserved floating point attribute |
| 0x24 | `f32` | `field_0x24` | Reserved floating point attribute |
| 0x28 | `u8` | `msgGroup` | Message group index |
| 0x29 | `u8` | `pad29` | Alignment padding |
| 0x2A | `u16` | `stageTitleNo` | Stage title message ID |
| 0x2C | `u8[16]` | `particleNo` | Stage particle bank index table |

---

### `DzsSclsEntry` (0xD bytes)

Stage Scene Change / Exit Chunk Entry (0x0D bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `char[8]` | `stage` | Destination stage name ASCII string (8 bytes) |
| 0x08 | `u8` | `start` | Destination spawn / start point ID |
| 0x09 | `s8` | `room` | Destination room ID (-1 for current room) |
| 0x0A | `u8` | `timeHigh` | Time transition parameters (bits4-7 timeH) |
| 0x0B | `u8` | `sceneOptions` | Scene options (bits0-3 sceneLayer, bit4 timeH bit, bits5-7 wipeTime) |
| 0x0C | `u8` | `wipe` | Screen transition wipe effect type |

---

### `DzsArrowEntry` (0x14 bytes)

Stage Actor / Arrow Positioning Chunk Entry (0x14 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `f32` | `posX` | X world position coordinate |
| 0x04 | `f32` | `posY` | Y world position coordinate |
| 0x08 | `f32` | `posZ` | Z world position coordinate |
| 0x0C | `s16` | `angleX` | X rotation angle |
| 0x0E | `s16` | `angleY` | Y rotation angle |
| 0x10 | `s16` | `angleZ` | Z rotation angle |
| 0x12 | `s16` | `padding` | Alignment padding |

---

### `DzsSoundEntry` (0x1C bytes)

Stage Ambient Sound Source Chunk Entry (0x1C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `char[8]` | `name` | Ambient sound effect identifier string |
| 0x08 | `f32` | `posX` | Sound emitter X coordinate |
| 0x0C | `f32` | `posY` | Sound emitter Y coordinate |
| 0x10 | `f32` | `posZ` | Sound emitter Z coordinate |
| 0x14 | `u8[7]` | `params` | Sound source parameters (volume, radius, modulation) |
| 0x1B | `u8` | `padding` | Alignment padding to 0x1C bytes |

---

### `DzsChunk` (0xC bytes)

Scene Layer Chunk Section Header (0x0C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC chunk identifier ('STAG', 'SCLS', 'AROB', 'SOUN') |
| 0x04 | `u32` | `entryCount` | Number of entries in chunk |
| 0x08 | `u32` | `offset` | Original file offset to chunk entries |
| 0x0C | `DzsChunkKind` | `kind` | Decoded chunk kind |
| - | `vector<u8>` | `data` | Raw chunk entry payload |
| - | `vector<DzsStagEntry>` | `stagEntries` | STAG actor placement entries |
| - | `vector<DzsSclsEntry>` | `sclsEntries` | SCLS multi-actor set entries |
| - | `vector<DzsArrowEntry>` | `arrowEntries` | AROB camera/arrow entries |
| - | `vector<DzsSoundEntry>` | `soundEntries` | SOUN sound source entries |

---

### `DzsFile` (0x4 bytes)

Top-Level Asset Representation for .dzs and .dzr files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `chunkCount` | Total number of chunks in file |
| - | `vector<DzsChunk>` | `chunks` | List of scene definition chunks |

---
