# AAF Format Specification

In place byte swapper and data model for the JAudio init data (.aaf) container.
All multi-byte integers in file streams are big-endian.

> **Warning:** This is not "Advanced Authoring Format" of the same extension.

## References

- JSystem JAudio2 (JAIInitData.cpp, JAIFx.cpp, InitData.h, Fx.h)
- CloudModding ZGCN Wiki, "AAF" (https://wiki.cloudmodding.com/zgcn/AAF)

## Structure Specifications

### `AafPointer` (0xC bytes)

(offset, size, type/flags) int32 triplet, 0x0C bytes.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `offset` | Byte offset of the target blob from the file start |
| 0x04 | `u32` | `size` | Byte size of the target blob |
| 0x08 | `u32` | `type` | Record type, or flags for pointer table entries |

---

### `AafRecord` (0x10 bytes)

One record of the tag stream, in file order.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `AafTag` | `tag` | Record tag |
| 0x04 | `AafPointer` | `pointer` | Argument triplet of a pointer record |
| - | `vector<AafPointer>` | `table` | Entries of an inline IBNK/WSYS table |
| - | `vector<u32>` | `opaque` | Words of an unknown record, up to and including the zero |

---

### `AafSoundSceneTable` (0x4 bytes)

Tag 6: sound scene table, a u32 scene count followed by one u32 byte offset per scene.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `sceneCount` | Number of scenes |
| - | `vector<u32>` | `sceneOffsets` | Byte offsets of each scene, relative to the table |

---

### `AafFxLineConfig` (0x20 bytes)

Tag 7: one JASDsp::FxlineConfig_ line (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u8` | `mStatus` | Effect enable flag, copied to JASDsp::Fxline::mBufferStatus |
| 0x01 | `u16` | `mSendA` | First send selector, an index into JASDsp::SEND_TABLE |
| 0x03 | `s16` | `mSendAValue` | Value applied to the first send |
| 0x05 | `u16` | `mSendB` | Second send selector, an index into JASDsp::SEND_TABLE |
| 0x07 | `s16` | `mSendBValue` | Value applied to the second send |
| 0x09 | `u32` | `mBufferCount` | Number of 0xA0-byte effect buffers |
| 0x0D | `s16[8]` | `mParams` | Eight pass-through effect parameters |

---

### `AafFxScene` (0x14 bytes)

Tag 7: DSP FX scene blob (JAInter::Fx::Init plus four FxlineConfig_ lines per scene).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `mSceneMax` | Number of scenes |
| 0x04 | `u32` | `mBufferMax1` | Buffer maximum for FX line 1 |
| 0x08 | `u32` | `mBufferMax2` | Buffer maximum for FX line 2 |
| 0x0C | `u32` | `mBufferMax3` | Buffer maximum for FX line 3 |
| 0x10 | `u32` | `mBufferMax4` | Buffer maximum for FX line 4 |
| - | `vector<u32>` | `mSceneOffsets` | Byte offsets of each scene block, relative to the blob |
| - | `vector<AafFxLineConfig[4]>` | `mLines` | Four FX lines per scene |

---
