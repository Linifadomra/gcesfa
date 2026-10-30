# BAA Format Specification

Data model for the JAudio2 BAA (.baa) audio archive format.

## References

- JSystem JAudio2 (JAUAudioArcInterpreter.cpp)
- Twilight Princess Z2AudioLib (Z2AudioArcLoader.cpp, Z2FxLineMgr.cpp)
- vgmstream (src/meta/jaudio.c)

## Structure Specifications

### `BaaCommand` (0x19 bytes)

Audio Archive Command Entry (FourCC tag plus its arguments).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC command tag, host order |
| 0x04 | `u32[3]` | `args` | Word arguments: file offsets and bank indices |
| 0x10 | `u8[4]` | `byteArgs` | Byte arguments, used by 'sect' only |
| 0x14 | `u32` | `argCount` | Argument count, words or bytes |
| 0x18 | `bool` | `byteArguments` | True when the arguments are single bytes |

---

### `BaaSubBank` (0xD bytes)

Audio sub-bank declared by a command of the BAA stream.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `bool` | `waveSystem` | True for a WSYS blob, false for an IBNK blob |
| 0x01 | `u32` | `id` | Virtual bank id |
| 0x05 | `u32` | `offset` | Blob offset inside the BAA file |
| 0x09 | `u32` | `size` | Blob size |

---

### `BaaFile` (0xC bytes)

Top-Level Asset Representation for .baa files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Magic identifier 'AA_<' |
| 0x04 | `u32` | `terminator` | Command stream terminator '>_AA' |
| 0x08 | `u32` | `payloadOffset` | Offset just past the terminator |
| - | `vector<BaaCommand>` | `commands` | Command stream entries |
| - | `vector<BaaSubBank>` | `subBanks` | Audio sub-banks |
| - | `vector<u8>` | `payload` | Sub-blob bytes |

---

### `Z2FxLineConfigSingle` (0x18 bytes)

Reverb / FX line configuration single channel record (0x18 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `mode` | FX mode / enable flag |
| 0x01 | `u8` | `inputBus` | Input bus send table index |
| 0x02 | `u8` | `outputBus` | Output bus send table index |
| 0x03 | `u8` | `delayBufferSize` | Delay buffer size factor (in units of 0xA0 bytes) |
| 0x04 | `s16` | `primaryGain` | Primary feedback / wet gain |
| 0x06 | `s16` | `secondaryGain` | Secondary feedback gain |
| 0x08 | `s16[8]` | `filterCoeffs` | 8-tap IIR/FIR filter coefficients |

---

### `Z2FxLineConfig` (0x30 bytes)

Full Dual-channel Reverb / FX line configuration (0x30 bytes) stored inside 'bfca' RARC.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `Z2FxLineConfigSingle` | `lineA` | Left / primary line stereo configuration (0x18 bytes) |
| 0x18 | `Z2FxLineConfigSingle` | `lineB` | Right / secondary line stereo configuration (0x18 bytes) |

---
