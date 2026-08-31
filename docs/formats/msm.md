# MSM Format Specification

Data model for the .msm (Mario Party 4, 5, 6, 7 and DDR Mario Mix) audio container format.
All multi-byte integers in file streams are big-endian.

## References

- [https://github.com/Yoshimaster96/mpgc-sound-tools/wiki/MSM-File-Format](https://github.com/Yoshimaster96/mpgc-sound-tools/wiki/MSM-File-Format)
- [https://github.com/Yoshimaster96/mpgc-sound-tools](https://github.com/Yoshimaster96/mpgc-sound-tools)
- [https://github.com/AxioDL/amuse](https://github.com/AxioDL/amuse)

## Structure Specifications

### `MsmChunkDesc` (0x8 bytes)

Chunk Descriptor (8 bytes). Interleaved offset and size pairs.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `offset` | Absolute file offset to chunk data in bytes |
| 0x04 | `u32` | `size` | Size of chunk data in bytes |

---

### `MsmHeader` (0x80 bytes)

File Header (0x80 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `char[4]` | `magic` | Magic bytes "GSND" |
| 0x04 | `u32` | `version` | Format version (observed as 2) |
| 0x08 | `u32` | `fileSize` | Total file size in bytes |
| 0x0C | `u32` | `reserved` | Reserved, always 0 |
| 0x10 | `MsmChunkDesc[9]` | `chunks` | Descriptors for chunks 0 through 8 |
| 0x58 | `u8[40]` | `padding` | Padding to 0x80 bytes |

---

### `MsmInfo` (0x40 bytes)

Chunk 0: MSM_INFO (0x40 bytes). System-wide audio configuration.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `voices` | Maximum simultaneous voices |
| 0x01 | `u8` | `music` | Maximum music channels |
| 0x02 | `u8` | `sfx` | Maximum sound effect channels |
| 0x03 | `u8` | `grpMax` | Maximum groups (typically 127) |
| 0x04 | `u16` | `musMax` | Maximum music sequences |
| 0x06 | `u16` | `seMax` | Maximum sound effects |
| 0x08 | `u8` | `musChanMax` | Maximum music sub-channels |
| 0x09 | `u8` | `stackDepthA` | Group stack A depth |
| 0x0A | `u8` | `stackDepthB` | Group stack B depth |
| 0x0B | `u8` | `surroundF` | Surround sound flag (0 for stereo, 1 for surround) |
| 0x0C | `u8[2]` | `unkC` | Unknown parameters |
| 0x0E | `u8` | `auxParamA` | Auxiliary effect A parameter index |
| 0x0F | `u8` | `auxParamB` | Auxiliary effect B parameter index |
| 0x10 | `s32` | `minMem` | Minimum memory buffer allocation in bytes |
| 0x14 | `s32` | `aramSize` | Audio RAM buffer size in bytes |
| 0x18 | `s32` | `grpBufSizeA` | Group buffer A size in bytes |
| 0x1C | `s32` | `grpBufSizeB` | Group buffer B size in bytes |
| 0x20 | `s32` | `dummyMusSize` | Dummy music sequence buffer size in bytes |
| 0x24 | `s32` | `unk24` | Unknown reserved buffer size |
| 0x28 | `u8` | `baseGrpNum` | Number of base group IDs |
| 0x29 | `s8[23]` | `baseGrp` | Base group ID list, unused slots are zero |

---

### `MsmAuxParamReverbStd` (0x1C bytes)

Chunk 1: MSM_AUXPARAM Reverb Standard parameters (28 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tempDisableFX` | Temporary disable flag |
| 0x04 | `f32` | `coloration` | Coloration filter parameter |
| 0x08 | `f32` | `mix` | Wet/dry mix ratio |
| 0x0C | `f32` | `time` | Reverb decay time in seconds |
| 0x10 | `f32` | `damping` | High-frequency damping factor |
| 0x14 | `f32` | `preDelay` | Pre-delay time in seconds |
| 0x18 | `f32` | `crosstalk` | Channel crosstalk parameter |

---

### `MsmAuxParamReverbHi` (0x1C bytes)

Chunk 1: MSM_AUXPARAM Reverb High Quality parameters (28 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tempDisableFX` | Temporary disable flag |
| 0x04 | `f32` | `coloration` | Coloration filter parameter |
| 0x08 | `f32` | `mix` | Wet/dry mix ratio |
| 0x0C | `f32` | `time` | Reverb decay time in seconds |
| 0x10 | `f32` | `damping` | High-frequency damping factor |
| 0x14 | `f32` | `preDelay` | Pre-delay time in seconds |
| 0x18 | `f32` | `crosstalk` | Channel crosstalk parameter |

---

### `MsmAuxParamChorus` (0xC bytes)

Chunk 1: MSM_AUXPARAM Chorus parameters (12 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `baseDelay` | Base delay time in milliseconds |
| 0x04 | `u32` | `variation` | Delay variation range in milliseconds |
| 0x08 | `u32` | `period` | Modulation period in milliseconds |

---

### `MsmAuxParamDelay` (0x24 bytes)

Chunk 1: MSM_AUXPARAM Delay parameters (36 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32[3]` | `delay` | Per-channel delay times (left, right, surround) |
| 0x0C | `u32[3]` | `feedback` | Per-channel feedback ratios |
| 0x18 | `u32[3]` | `output` | Per-channel output gain levels |

---

### `MsmAuxParam` (0x28 bytes)

Chunk 1: MSM_AUXPARAM Entry (0x28 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `s8` | `type` | Effect type (0 for ReverbStd, 1 for ReverbHi, 2 for Chorus, 3 for Delay) |
| 0x01 | `u8[3]` | `pad` | Alignment padding |
| 0x04 | `MsmAuxParamReverbHi` | `revHi` | High quality reverb parameters when type is 0 |
| 0x20 | `MsmAuxParamReverbStd` | `revStd` | Standard reverb parameters when type is 1 |
| 0x3C | `MsmAuxParamChorus` | `chorus` | Chorus parameters when type is 2 |
| 0x48 | `MsmAuxParamDelay` | `delay` | Delay parameters when type is 3 |
| - | `vector<u8>` | `unionTail` | Unused tail bytes of the 0x24 union region |

---

### `MsmGroupDirEntry` (0x20 bytes)

Chunk 2: Group Directory Entry (0x20 bytes per MSM_GRP_INFO entry).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `groupId` | Sound group identifier |
| 0x02 | `s8` | `stackNo` | Group stack index (0 for stack A, 1 for stack B) |
| 0x03 | `s8` | `subGrpId` | Sub-group identifier |
| 0x04 | `u32` | `bankOffset` | Relative offset to group data in chunk 5 |
| 0x08 | `u32` | `bankSize` | Total size of group data in chunk 5 (0 if unused slot) |
| 0x0C | `u32` | `sampDataOffset` | Relative offset to sample audio data in chunk 6 |
| 0x10 | `u32` | `sampDataSize` | Total size of sample audio data in chunk 6 |
| 0x14 | `u8[12]` | `padding` | Unused padding bytes |

---

### `MsmSequenceDirEntry` (0x10 bytes)

Chunk 3: Sequence Directory Entry (0x10 bytes per MSM_SONG_INFO entry).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `soundGroupId` | Sound group identifier |
| 0x02 | `u16` | `songId` | Sequence song identifier |
| 0x04 | `u32` | `songOffset` | Relative byte offset in group SNG or chunk 7 |
| 0x08 | `u32` | `songSize` | Size of sequence binary data in bytes |
| 0x0C | `s8` | `songGroup` | Group directory index, or negative for chunk 7 |
| 0x0D | `s8` | `volume` | Master sequence volume |
| 0x0E | `u8[2]` | `padding` | Unused alignment padding |

---

### `MsmSeEntry` (0x10 bytes)

Chunk 4: MSM_SE Sound Effect Entry (0x10 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `gid` | Group identifier containing the sound effect |
| 0x02 | `u16` | `fxId` | Sound effect macro index or sample index |
| 0x04 | `u8` | `vol` | Initial volume level (0 to 127) |
| 0x05 | `u8` | `pan` | Initial stereo panning position (0 left, 64 center, 127 right) |
| 0x06 | `u16` | `pitchBend` | Initial pitch bend offset (0x2000 for center/unaltered pitch) |
| 0x08 | `u8` | `span` | Stereo span parameter |
| 0x09 | `u8` | `reverb` | Reverb send level |
| 0x0A | `u8` | `chorus` | Chorus send level |
| 0x0B | `u8` | `emitterF` | 3D emitter flag |
| 0x0C | `u8` | `component` | Voice component index |
| 0x0D | `u8[3]` | `padding` | Unused padding bytes |

---

### `MsmGroupHeader` (0x10 bytes)

Chunk 5: Group Bank Sub-header (0x10 bytes). Start of group bank data in chunk 5.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `poolOffset` | Offset to POOL_DATA relative to group header start |
| 0x04 | `u32` | `projOffset` | Offset to PROJ_DATA relative to group header start |
| 0x08 | `u32` | `sdirOffset` | Offset to SDIR sample directory relative to group header start |
| 0x0C | `u32` | `sngBaseOffset` | Offset to ARR_DATA sequence region relative to group header start |

---

### `MsmPoolData` (0x10 bytes)

Chunk 5: POOL_DATA Header (0x10 bytes). Root offsets to MusyX sound object chains.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `macroOff` | Offset to macro chain relative to POOL_DATA start |
| 0x04 | `u32` | `curveOff` | Offset to volume/pitch curve chain relative to POOL_DATA start |
| 0x08 | `u32` | `keymapOff` | Offset to keymap chain relative to POOL_DATA start |
| 0x0C | `u32` | `layerOff` | Offset to layer chain relative to POOL_DATA start |

---

### `MsmMemData` (0x8 bytes)

Chunk 5: MEM_DATA Node Header (0x08 bytes). Linked-list node in POOL_DATA chains.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `nextOff` | Offset to next node (0xFFFFFFFF indicates end of list) |
| 0x04 | `u16` | `id` | Sound object identifier |
| 0x06 | `u16` | `reserved` | Alignment padding field, always 0 |

---

### `MsmMacroStep` (0x8 bytes)

Chunk 5: Macro Step Command (0x08 bytes). Individual instruction in MusyX macro program.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `cmdPara0` | Opcode (bits 0-6) and first command parameter |
| 0x04 | `u32` | `cmdPara1` | Second command parameter or branch target offset |

---

### `MsmKeymapEntry` (0x8 bytes)

Chunk 5: Keymap Entry (0x08 bytes). Maps MIDI key notes to macro or layer identifiers.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `id` | Target macro or layer sound identifier |
| 0x02 | `s8` | `transpose` | Key transposition offset in semitones (-128 to 127) |
| 0x03 | `u8` | `panning` | Panning override (0 to 127, or 0x80 for default) |
| 0x04 | `s16` | `prioOffset` | Voice allocation priority offset |
| 0x06 | `u8[2]` | `reserved` | Reserved padding |

---

### `MsmLayerEntry` (0xC bytes)

Chunk 5: Layer Entry (0x0C bytes). Defines simultaneous layered voice elements.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `id` | Target sound macro, keymap, or nested layer identifier |
| 0x02 | `u8` | `keyLow` | Lower key split boundary (0 to 127) |
| 0x03 | `u8` | `keyHigh` | Upper key split boundary (0 to 127) |
| 0x04 | `s8` | `transpose` | Semitone transposition offset |
| 0x05 | `u8` | `volume` | Element volume scale (0 to 127) |
| 0x06 | `u8` | `panning` | Element panning override (0 to 127, or 0x80 for default) |
| 0x07 | `u8[3]` | `reserved` | Alignment padding |
| 0x0A | `s16` | `prioOffset` | Voice allocation priority offset for this layer element |

---

### `MsmProjGroupData` (0x28 bytes)

Chunk 5: PROJ_DATA Group Node (0x28 bytes). Defines instrument programs and sound effect banks.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `nextOff` | Offset to next group node (0xFFFFFFFF indicates end of list) |
| 0x04 | `u16` | `id` | Project group identifier |
| 0x06 | `u16` | `type` | Group type (0 for song instrument bank, 1 for sound effect bank) |
| 0x08 | `u32` | `macroOff` | Offset to macro ID reference list relative to PROJ_DATA start |
| 0x0C | `u32` | `sampleOff` | Offset to sample ID reference list relative to PROJ_DATA start |
| 0x10 | `u32` | `curveOff` | Offset to curve ID reference list relative to PROJ_DATA start |
| 0x14 | `u32` | `keymapOff` | Offset to keymap ID reference list relative to PROJ_DATA start |
| 0x18 | `u32` | `layerOff` | Offset to layer ID reference list relative to PROJ_DATA start |
| 0x1C | `u32` | `normpageOff` | Offset to normal MIDI program page table (type 0) or FX table (type 1) |
| 0x20 | `u32` | `drumpageOff` | Offset to drum MIDI program page table (type 0 only) |
| 0x24 | `u32` | `midiSetupOff` | Offset to MIDI channel setup table (type 0 only) |

---

### `MsmFxDataHeader` (0x4 bytes)

Chunk 5: FX_DATA Header (0x04 bytes). Header for sound effect dispatch tables.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `num` | Number of FX_TAB entries in this table |
| 0x02 | `u16` | `reserved` | Reserved alignment field, always 0 |

---

### `MsmFxTabEntry` (0xA bytes)

Chunk 5: FX_TAB Entry (0x0A bytes). Sound effect voice definition.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `id` | Sound effect identifier |
| 0x02 | `u16` | `macro` | Macro program identifier |
| 0x04 | `u8` | `maxVoices` | Maximum simultaneous polyphonic voices (1 to 64) |
| 0x05 | `u8` | `priority` | Voice allocation priority (0 to 255) |
| 0x06 | `u8` | `volume` | Default playback volume (0 to 127) |
| 0x07 | `u8` | `panning` | Default stereo panning (0 to 127) |
| 0x08 | `u8` | `key` | Base MIDI key note (0 to 127) |
| 0x09 | `u8` | `vGroup` | Volume group index for master volume control |

---

### `MsmPageEntry` (0x6 bytes)

Chunk 5: PAGE Entry (0x06 bytes). MIDI program change mapping entry.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `macro` | Target sound macro, keymap, or layer identifier |
| 0x02 | `u8` | `prio` | Note priority for this program |
| 0x03 | `u8` | `maxVoices` | Voice limit for this program |
| 0x04 | `u8` | `index` | MIDI program number (0 to 127, 0xFF indicates end of table) |
| 0x05 | `u8` | `reserved` | Reserved alignment byte |

---

### `MsmMidiChannelSetup` (0x5 bytes)

Chunk 5: MIDI Channel Setup (0x05 bytes). Per-channel default configuration.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `program` | Default program number assigned to this MIDI channel |
| 0x01 | `u8` | `volume` | Default channel volume controller value (0 to 127) |
| 0x02 | `u8` | `panning` | Default channel pan controller value (0 to 127) |
| 0x03 | `u8` | `unk03` | Channel reverberation send level |
| 0x04 | `u8` | `unk04` | Channel chorus send level |

---

### `MsmMidiSetupEntry` (0x54 bytes)

Chunk 5: MIDI Setup Entry (0x54 bytes). Default channel states for a music sequence.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `songId` | Music sequence song identifier (0xFFFF indicates end of list) |
| 0x02 | `u16` | `reserved` | Reserved alignment field |
| 0x04 | `MsmMidiChannelSetup[16]` | `channels` | Initial settings for MIDI channels 0 through 15 |

---

### `MsmTrackEntry` (0xC bytes)

Chunk 5: Track Entry (0x0C bytes). Pattern placement in MusyX sequence tracks.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `time` | Sequence tick time for this event |
| 0x04 | `u16` | `pattern` | Pattern index, or 0xFFFE for loop marker, 0xFFFF for track end |
| 0x06 | `s8` | `transpose` | Track transposition in semitones (or loop target index on 0xFFFE) |
| 0x07 | `s8` | `velocityAdd` | Track velocity offset |
| 0x08 | `u8[2]` | `reserved` | Reserved alignment padding |

---

### `MsmNoteData` (0x6 bytes)

Chunk 5: Note Data Event (0x06 bytes). Note event or controller event in pattern streams.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `time` | Relative tick delta from pattern start |
| 0x02 | `u8` | `key` | MIDI note key (0 to 127), or control change command if bit 7 is set |
| 0x03 | `u8` | `velocity` | Note velocity (0 to 127), or controller parameter (0xFF/0xFF is end marker) |
| 0x04 | `u16` | `length` | Note duration in sequence ticks |

---

### `MsmSdirEntry` (0x20 bytes)

Chunk 5: SDIR Sample Entry (0x20 bytes). Matches MusyX SDIR_DATA_INTER format.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `sampleId` | Sample identifier |
| 0x02 | `u16` | `referenceCount` | Reference count |
| 0x04 | `u32` | `sampleOffset` | Byte offset into group sample audio data in chunk 6 |
| 0x08 | `u32` | `runtimeAddress` | Runtime memory address slot, must be 0 on disk |
| 0x0C | `u32` | `info` | Sample metadata packed as [baseKey:8][flags:8][sampleRate:16] |
| 0x10 | `u32` | `numSamplesAndFmt` | Sample count in lower 24 bits, format type in upper 8 bits |
| 0x14 | `u32` | `loopStartSample` | Loop start position in samples |
| 0x18 | `u32` | `loopLengthSamples` | Loop length in samples (0 if non-looping) |
| 0x1C | `u32` | `adpcmParmOffset` | Byte offset to ADPCM coefficients relative to SDIR start |

---

### `MsmAdpcmCoefs` (0x28 bytes)

Chunk 5: ADPCM Coefficients (0x28 bytes). Filter coefficients for DSP ADPCM decoding.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `bytesPerFrame` | Bytes per ADPCM frame (always 8 bytes = 14 samples) |
| 0x02 | `u8` | `ps` | Initial predictor and scale byte |
| 0x03 | `u8` | `loopPs` | Loop point predictor and scale byte |
| 0x04 | `s16` | `hist2` | Initial history sample 2 |
| 0x06 | `s16` | `hist1` | Initial history sample 1 |
| 0x08 | `s16[16]` | `coefs` | Eight pairs of 16-bit decoding coefficients |

---

### `MsmSdirSample` (0x48 bytes)

Chunk 5: Complete Sample Definition with Coefficients (0x48 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `MsmSdirEntry` | `entry` | Sample directory header (0x20 bytes) |
| 0x20 | `MsmAdpcmCoefs` | `coefs` | DSP ADPCM decoding coefficients (0x28 bytes) |

---

### `MsmGroup` (0x12 bytes)

Group Bank Container. Combines chunk 5 bank metadata and chunk 6 audio samples.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `MsmGroupHeader` | `header` | Group sub-header at start of chunk 5 (0x10 bytes) |
| - | `vector<MsmSdirSample>` | `sdirSamples` | Array of parsed sample headers and coefficients in SDIR |
| 0x10 | `u16` | `sdirSentinelReferenceCount` | Reference count stored in sentinel entry |
| - | `vector<u8>` | `poolData` | Sound macro, curve, keymap, and layer structures in chunk 5 |
| - | `vector<u8>` | `projData` | Project sound bank and program mapping structures in chunk 5 |
| - | `vector<u8>` | `sngData` | MusyX sequence ARR track and pattern data in chunk 5 |
| - | `vector<u8>` | `sampData` | Raw ADPCM audio sample stream in chunk 6 |

---

### `MsmContainer` (0x9C bytes)

Top-Level Asset Representation for .msm files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `version` | Format version number |
| 0x04 | `u32` | `fileSize` | Total file size in bytes |
| 0x08 | `u32` | `reserved0` | Reserved alignment field |
| 0x0C | `u32[9]` | `chunkOffsets` | Absolute file offsets for chunks 0 through 8 |
| 0x30 | `u32[9]` | `chunkSizes` | Byte sizes for chunks 0 through 8 |
| 0x54 | `u8[8]` | `headerPadding` | Header alignment padding bytes from 0x58 to 0x60 |
| 0x5C | `MsmInfo` | `info` | Chunk 0: system audio configuration (MSM_INFO) |
| - | `vector<MsmAuxParam>` | `auxParams` | Chunk 1: audio effects parameter array (MSM_AUXPARAM) |
| - | `vector<MsmGroupDirEntry>` | `groupDirectory` | Chunk 2: sound group directory (MSM_GRP_INFO) |
| - | `vector<MsmSequenceDirEntry>` | `sequenceDirectory` | Chunk 3: music sequence directory (MSM_SONG_INFO) |
| - | `vector<MsmSeEntry>` | `seEntries` | Chunk 4: parsed sound effect definitions (MSM_SE) |
| - | `vector<u8>` | `chunk4Raw` | Chunk 4: raw bytes in source byte order |
| - | `vector<u8>` | `chunk5Backing` | Chunk 5: raw backing bytes preserving inter-group gaps |
| - | `vector<u8>` | `chunk6Backing` | Chunk 6: raw backing bytes preserving sample gaps |
| - | `vector<MsmGroup>` | `groups` | Chunks 5 and 6: sound groups containing instrument banks and audio samples |
| - | `vector<u16>` | `chunk7Entries` | Chunk 7: sequence index lookup table entries |
| - | `vector<u8>` | `chunk7Raw` | Chunk 7: dummy ARR stream in source byte order |
| - | `vector<u8>` | `chunk8Raw` | Chunk 8: auxiliary sequence metadata table |

---
