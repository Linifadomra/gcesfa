# IBNK Format Specification

In place byte swapper for the JAudio2 IBNK instrument bank blob, which a .baa archive
carries at a baked in offset, so the swap is size preserving and only changes the byte
order of scalar fields. Only version 1 banks are handled, the version every Twilight
Princess bank uses.
Chunks follow the header back to back, the next starting at (chunk + 0x0B + size) & ~3,
ending at the blob size or the first zero tag. Banks carry ENVT, OSCT, RAND, SENS, INST,
PMAP, PERC and LIST. INST, PMAP and PERC are containers whose entries are reached through
the LIST offset table or a percussion offset table rather than by walking them.
The two members the parser reads through a u8 lvalue are left alone, the oscillator target
and the percussion pan, along with the padding after them. Tags are declared as u32 and
compared against multi-character literals, so they are swapped like any other scalar.
All multi-byte integers in file streams are big-endian.

## References

- JSystem JAudio2 (JASBNKParser.cpp, JASBNKParser.h)

## Structure Specifications

### `IbnkFileHeader` (0x20 bytes)

IBNK File Header (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Magic identifier 'IBNK' |
| 0x04 | `u32` | `size` | Blob size in bytes, understated by a few banks |
| 0x08 | `u32` | `id` | Global bank identifier |
| 0x0C | `u32` | `version` | Format version, 1 here |
| 0x10 | `u8[1]` | `padding` | Header padding, read as bytes and never reordered |

---

### `IbnkChunk` (0x8 bytes)

IBNK Chunk Header (0x08 bytes), the first at blob offset 0x20.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | Chunk tag, ENVT OSCT RAND SENS INST PMAP PERC or LIST |
| 0x04 | `u32` | `size` | Payload size in bytes |

---

### `IbnkOscillator` (0x1C bytes)

IBNK Oscillator Record (0x1C bytes), one per entry of the OSCT chunk.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Magic identifier 'Osci' |
| 0x04 | `u8` | `target` | Modulation target, read as a byte and never reordered, followed by three padding bytes |
| 0x05 | `f32` | `rate` | Modulation rate |
| 0x09 | `u32` | `attackOffset` | Byte offset of the attack envelope in the ENVT payload |
| 0x0D | `u32` | `releaseOffset` | Byte offset of the release envelope in the ENVT payload |
| 0x11 | `f32` | `scale` | Output scale |
| 0x15 | `f32` | `vertex` | Output vertex |

---

### `IbnkVelocityMap` (0x10 bytes)

IBNK Velocity Region (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `highVelocity` | Upper velocity bound, carried in the most significant byte |
| 0x04 | `u32` | `waveId` | Wave identifier, carried in the low half of the word |
| 0x08 | `f32` | `volume` | Region volume |
| 0x0C | `f32` | `pitch` | Region pitch |

---

### `IbnkKeymap` (0x8 bytes)

IBNK Key Region (0x08 bytes), followed by one velocity region per region.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `highKey` | Upper key bound, carried in the most significant byte |
| 0x04 | `u32` | `velocityRegionCount` | Number of velocity regions that follow |

---

### `IbnkInstrument` (0x8 bytes)

IBNK Instrument Record, variable length, reached through the LIST offset table.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Magic identifier 'Inst' |
| 0x04 | `u32` | `oscillatorCount` | Number of OSCT indices that follow, then an effect count and its indices, the key regions, and the volume and pitch |

---

### `IbnkPercussion` (0x8 bytes)

IBNK Percussion Record, variable length, reached through the LIST offset table.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Magic identifier 'Perc' |
| 0x04 | `u32` | `keyCount` | Number of key offsets that follow, zero where the key is unused |

---

### `IbnkPercussionMap` (0x13 bytes)

IBNK Percussion Key Record, variable length, reached through a percussion offset table.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Magic identifier 'Pmap' |
| 0x04 | `f32` | `volume` | Key volume |
| 0x08 | `f32` | `pitch` | Key pitch |
| 0x0C | `u8` | `pan` | Stereo pan, read as a byte and never reordered, followed by one padding byte |
| 0x0D | `u16` | `release` | Release time |
| 0x0F | `u32` | `oscillatorCount` | Number of OSCT indices that follow, then a velocity region count and its regions |

---
