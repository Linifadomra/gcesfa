# IBNK Format Specification

In place byte swapper for the JAudio2 IBNK instrument bank blob, which a .baa archive
wraps at a hardcoded offset. For now, only version 1 banks are handled.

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

### `IbnkKeyRegion` (0xD bytes)

Resolved key region of an instrument program.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| - | `size_t` | `velocityOffset` | - |
| 0x00 | `u8` | `highKey` | Upper key bound |
| 0x01 | `int` | `waveId` | Wave id of the first velocity region |
| 0x05 | `f32` | `volume` | Region volume |
| 0x09 | `f32` | `pitch` | Region pitch |

---

### `IbnkDrum` (0x11 bytes)

Resolved percussion key of a drum program.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| - | `size_t` | `velocityOffset` | - |
| - | `size_t` | `mapOffset` | - |
| 0x00 | `bool` | `present` | False when the key has no Pmap record |
| 0x01 | `u16` | `waveId` | Wave id of the first velocity region |
| 0x03 | `f32` | `volume` | Key volume |
| 0x07 | `f32` | `pitch` | Key pitch |
| 0x0B | `f32` | `pan` | Stereo pan, 0 left to 1 right |
| 0x0F | `u16` | `release` | Release time |

---

### `IbnkProgram` (0x1 bytes)

Instrument bank program, either a key-mapped instrument or a drum kit.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| - | `size_t` | `offset` | - |
| - | `vector<u32>` | `oscillators` | - |
| 0x00 | `bool` | `percussion` | True when built from a Perc record |
| - | `vector<IbnkKeyRegion>` | `keyRegions` | Key regions in file order |
| - | `vector<IbnkDrum>` | `drums` | Drum keys indexed by note |

---

### `IbnkEnvelopePoint` (0x6 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `s16` | `mode` | - |
| 0x02 | `s16` | `time` | - |
| 0x04 | `s16` | `value` | - |

---

### `IbnkFile` (0x20 bytes)

Top-Level Asset Representation for IBNK blobs.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| - | `size_t` | `programTableOffset` | - |
| - | `size_t` | `envelopeOffset` | - |
| - | `size_t` | `oscillatorOffset` | - |
| - | `vector<IbnkOscillator>` | `oscillators` | - |
| - | `vector<IbnkEnvelopePoint>` | `envelope` | - |
| 0x00 | `IbnkFileHeader` | `header` | File header |
| - | `vector<IbnkProgram>` | `programs` | Programs in LIST order |
| - | `vector<u8>` | `data` | Blob bytes |

---
