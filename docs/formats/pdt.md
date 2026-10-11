# PDT Format Specification

Data model for the .pdt (MSM streamed-audio side file) format.
Used in Mario Party 4, 5, 6, and 7.

## References

- Mario Party 4 (msm_data.h)
- [https://github.com/AxioDL/musyx](https://github.com/AxioDL/musyx)

## Structure Specifications

### `PdtHeader` (0x20 bytes)

MSM_STREAM_HEADER (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `s16` | `version` | Format version (typically 1) |
| 0x02 | `s16` | `streamMax` | Maximum number of streams (0 indicates no stream data) |
| 0x04 | `s32` | `chanMax` | Maximum channels (typically 2 for stereo) |
| 0x08 | `s32` | `sampleFrq` | Sample frequency in Hz (typically 32000) |
| 0x0C | `s32` | `maxBufs` | Maximum buffers |
| 0x10 | `u32` | `streamPackListOfs` | Absolute file offset to stream pack list |
| 0x14 | `u32` | `adpcmParamOfs` | Absolute file offset to ADPCM parameters |
| 0x18 | `u32` | `streamPackOfs` | Absolute file offset to stream packs |
| 0x1C | `u32` | `sampleOfs` | Absolute file offset to raw sample data |

---

### `PdtStream` (0x8 bytes)

MSM_STREAM (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `s32` | `sampleOffset` | Byte offset into sample data section |
| 0x04 | `s16` | `adpcmParamIdx` | Index into ADPCM parameters array |
| 0x06 | `u16` | `pad` | Alignment padding |

---

### `PdtStreamPack` (0x20 bytes)

MSM_STREAM_PACK (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `s8` | `flag` | Bit flags (bit0 for stereo, bit1 for loop) |
| 0x01 | `s8` | `vol` | Volume level (0 to 127) |
| 0x02 | `s8` | `pan` | Panning position (0 left, 64 center, 127 right) |
| 0x03 | `s8` | `span` | Surround panning position |
| 0x04 | `s8` | `auxA` | Auxiliary channel send A level |
| 0x05 | `s8` | `auxB` | Auxiliary channel send B level |
| 0x06 | `u16` | `frq` | Playback sample frequency in Hz |
| 0x08 | `u32` | `loopOfsEnd` | Loop end position in samples |
| 0x0C | `u32` | `loopOfsStart` | Loop start position in samples |
| 0x10 | `PdtStream[2]` | `stream` | Left and right stream parameters (0x10 bytes) |

---

### `PdtAdpcmInfo` (0x20 bytes)

SND_ADPCMSTREAM_INFO (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `s16[16]` | `coefTab` | Sixteen ADPCM prediction coefficients for decoding GameCube DSP ADPCM audio |

---

### `PdtContainer` (0x20 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `PdtHeader` | `header` | Streamed audio header (0x20 bytes) |
| - | `vector<u32>` | `streamPackList` | Array of stream pack offset pointers |
| - | `vector<PdtAdpcmInfo>` | `adpcmParams` | ADPCM stream coefficient tables |
| - | `vector<PdtStreamPack>` | `streamPacks` | Stream pack parameter structures |
| - | `vector<u8>` | `sampleData` | Raw ADPCM audio sample stream |

---
