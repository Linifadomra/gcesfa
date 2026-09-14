# BAA Format Specification

Data model for the JAudio2 BAA (.baa) audio archive format.
A stream of FourCC commands between the 'AA_<' and '>_AA' tags, followed by the
sub-blobs their offset arguments point at. Only the command stream is swapped,
so the file length and every offset stay valid.
All multi-byte integers in file streams are big-endian.

## References

- JSystem JAudio2 (JAUAudioArcInterpreter.cpp)
- Twilight Princess Z2AudioLib (Z2AudioArcLoader.cpp, 'bfca' extension)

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
