# WSYS Format Specification

In place byte swapper for the JAudio2 WSYS wave system blob, which a .baa archive
carries at a baked in offset, so the swap is size preserving and only changes the
byte order of scalar fields. Every internal reference is a byte offset from the
start of the blob and stays numerically valid.
Fields the parser declares as byte arrays are left alone, which covers the .aw file
name and the 'SCNE' and 'C-DF' tags. The 'WSYS', 'WINF' and 'WBCT' tags are declared
as u32 and compared against multi-character literals, so they are swapped like any
other scalar.
All multi-byte integers in file streams are big-endian.

## References

- JSystem JAudio2 (JASWSParser.cpp, JASWSParser.h)

## Structure Specifications

### `WsysHeader` (0x18 bytes)

WSYS File Header (0x18 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Magic identifier 'WSYS' |
| 0x04 | `u32` | `size` | Total blob size in bytes |
| 0x08 | `u32` | `id` | Wave system identifier |
| 0x0C | `u32` | `waveTableSize` | Wave table size |
| 0x10 | `u32` | `archiveBankOffset` | Byte offset of the wave archive bank |
| 0x14 | `u32` | `ctrlGroupOffset` | Byte offset of the control group |

---

### `WsysWaveArchiveBank` (0x8 bytes)

WSYS Wave Archive Bank (0x08 bytes), followed by one archive offset per archive.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Magic identifier 'WINF' |
| 0x04 | `u32` | `archiveCount` | Number of wave archives |

---

### `WsysWaveArchive` (0x74 bytes)

WSYS Wave Archive (0x74 bytes), followed by one wave offset per wave.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `char[1]` | `name` | Name of the .aw file holding the samples, not byte order sensitive |
| 0x01 | `u32` | `waveCount` | Number of waves in this archive |

---

### `WsysWave` (0x24 bytes)

WSYS Wave Record (0x24 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `unknown00` | Unused leading byte |
| 0x01 | `u8` | `format` | Sample encoding format |
| 0x02 | `u8` | `baseKey` | Base key the sample is tuned to |
| 0x03 | `u8` | `padding` | Alignment padding |
| 0x04 | `f32` | `sampleRate` | Sample rate in hertz |
| 0x08 | `u32` | `awStart` | Start offset of the sample data in the .aw file |
| 0x0C | `u32` | `awEnd` | End offset of the sample data in the .aw file |
| 0x10 | `u32` | `loopFlags` | Loop enable flags |
| 0x14 | `u32` | `loopStart` | Loop start sample |
| 0x18 | `u32` | `loopEnd` | Loop end sample |
| 0x1C | `u32` | `sampleCount` | Total sample count |
| 0x20 | `s16` | `lastPredictor` | Last ADPCM sample predictor |
| 0x22 | `s16` | `penultimatePredictor` | Penultimate ADPCM sample predictor |

---

### `WsysCtrlGroup` (0xC bytes)

WSYS Control Group (0x0C bytes), followed by one scene offset per group.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Magic identifier 'WBCT' |
| 0x04 | `u32` | `unknown04` | Unused header word |
| 0x08 | `u32` | `groupCount` | Number of control scenes |

---

### `WsysCtrlScene` (0x10 bytes)

WSYS Control Scene (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8[1]` | `tag` | 'SCNE' magic and two unknown words, read as bytes and never reordered |
| 0x01 | `u32` | `ctrlOffset` | Byte offset of the control record |

---

### `WsysCtrl` (0x8 bytes)

WSYS Control Record (0x08 bytes), followed by one control wave offset per wave.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8[4]` | `tag` | 'C-DF' magic, read as bytes and never reordered |
| 0x04 | `u32` | `waveCount` | Number of control waves |

---

### `WsysCtrlWave` (0x4 bytes)

WSYS Control Wave Record (0x04 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `waveIndex` | Wave table index, carried in the low half of the word |

---
