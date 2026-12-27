# THP Format Specification

Data model and reader/writer for Tecmo Home Production (.thp) video format.

## References

- [https://www.lumasworkshop.com/wiki/THP_(File_Format)](https://www.lumasworkshop.com/wiki/THP_(File_Format))

## Structure Specifications

### `ThpHeader` (0x30 bytes)

THP Header (0x30 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Magic "THP0" in ASCII |
| 0x04 | `u32` | `version` | Version number |
| 0x08 | `u32` | `maxFrameSize` | Maximum Frame data size |
| 0x0C | `u32` | `maxAudioSamples` | Max no. of Audio Samples |
| 0x10 | `f32` | `frameRate` | Frame Rate |
| 0x14 | `u32` | `numFrames` | Total number of frames |
| 0x18 | `u32` | `firstFrameSize` | Length of the first frame |
| 0x1C | `u32` | `allFramesSize` | Length of ALL frames |
| 0x20 | `u32` | `componentsOffset` | Offset to components |
| 0x24 | `u32` | `frameOffsetsOffset` | Offset to FrameOffsetData |
| 0x28 | `u32` | `firstFrameOffset` | First frame offset |
| 0x2C | `u32` | `lastFrameOffset` | Last frame offset |

---

### `ThpCompInfo` (0x14 bytes)

THP Component Info Header (0x14 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `numComponents` | Number of components in this frame. Max is 16 |
| 0x04 | `u8[16]` | `componentTypes` | Component types (0 = video, 1 = audio, -1 = none) |

---

### `ThpVideoInfo` (0xC bytes)

THP Video Info (0x0C bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `width` | Video width in pixels |
| 0x04 | `u32` | `height` | Video height in pixels |
| 0x08 | `u32` | `videoType` | Video format: 0 = Non-interlaced, 1 = Interlaced |

---

### `ThpAudioInfo` (0x10 bytes)

THP Audio Info (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `channels` | Number of audio channels (0-2) |
| 0x04 | `u32` | `sampleRate` | Audio sample rate |
| 0x08 | `u32` | `numSamples` | Number of samples played |
| 0x0C | `u32` | `numTracks` | Number of tracks |

---

### `ThpFrameHeader` (0xC bytes)

THP Frame Header (0x0C bytes without audio, 0x10 bytes with audio).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `nextSize` | Size of next frame |
| 0x04 | `u32` | `prevSize` | Size of previous frame |
| 0x08 | `u32` | `imageSize` | Size of current frame |
| 0x0C | `u32` | `audioSize` | Size of audio (if there is audio in the frame) |

---

### `ThpAudioHeader` (0x50 bytes)

THP Audio Header (0x50 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `channelSize` | Channel size |
| 0x04 | `u32` | `numSamples` | Number of ADPCM samples |
| 0x08 | `s16[8][2]` | `lCoef` | Left channel coefficients |
| 0x28 | `s16[8][2]` | `rCoef` | Right channel coefficients |
| 0x48 | `s16` | `lPrev1` | Left channel previous 1 |
| 0x4A | `s16` | `lPrev2` | Left channel previous 2 |
| 0x4C | `s16` | `rPrev1` | Right channel previous 1 |
| 0x4E | `s16` | `rPrev2` | Right channel previous 2 |

---

### `ThpFrame` (0x68 bytes)

THP Movie Frame.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `offset` | Frame header offset |
| 0x04 | `u32` | `size` | Frame size in bytes |
| 0x08 | `u32` | `imageOffset` | Offset of the JPEG image data |
| 0x0C | `u32` | `imageSize` | Size of the JPEG image data |
| 0x10 | `u32` | `audioDataOffset` | Offset of the ADPCM data |
| 0x14 | `u32` | `audioSize` | Size of the audio block |
| 0x18 | `ThpAudioHeader` | `audioHeader` | Audio block header |
| - | `vector<u8>` | `imageBytes` | Raw JPEG frame payload for export |
| - | `vector<u8>` | `audioBytes` | Raw ADPCM audio block for export |

---

### `ThpFile` (0x60 bytes)

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `ThpHeader` | `header` | Container header |
| 0x30 | `ThpCompInfo` | `components` | Component table |
| 0x44 | `ThpVideoInfo` | `video` | Video component info |
| 0x50 | `ThpAudioInfo` | `audio` | Audio component info |
| - | `vector<ThpFrame>` | `frames` | Movie frames |

---
