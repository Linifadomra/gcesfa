# JPC Format Specification

Data model and reader/writer for Nintendo JSystem JPC particle container and JPA particle formats.
## Version Overview
| Game | Version / Magic | Header Size | Description |
|------|-----------------|-------------|-------------|
| Super Mario Sunshine | `JEFFjpa1` | 0x20 | Early standalone JPA |
| The Legend of Zelda: The Wind Waker | `JPAC1-00` | 0x20 | 0x20-byte JEFF particle sub-headers |
| Pikmin 2 | `JPAC1-00` / `JPAC2-10` | 0x20 / 0x10 | `JPAC1-00` effects (`eff_*.jpc`), tools support `2-10` |
| Mario Kart: Double Dash!!, The Legend of Zelda: Twilight Princess, Super Mario Galaxy, Super Mario Galaxy 2 | `JPAC2-10` | 0x10 | Compact 8-byte particle sub-headers |
| The Legend of Zelda: Skyward Sword | `JPAC2-11` | 0x10 | Minor revision |

## References

- [https://github.com/LagoLunatic/GCFT](https://github.com/LagoLunatic/GCFT)
- JSystem JParticle (JPAResourceLoader.h, JPAResourceManager.h, JPATexture.h)

## Structure Specifications

### `JpaBlock` (0x8 bytes)

JPA Particle Section Block (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC tag ('FLD1', 'KFA1', 'BEM1', 'BSP1', 'ESP1', 'SSP1', 'ETX1', 'TDB1') |
| 0x04 | `u32` | `size` | Block size including 8-byte header |
| - | `vector<u8>` | `data` | Raw block payload excluding 8-byte header |

---

### `JpaResource` (0x8 bytes)

JPA Particle Resource Header.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `resourceId` | User index / particle effect ID |
| 0x02 | `u16` | `numBlocks` | Number of sub-blocks in resource |
| 0x04 | `u8` | `fieldBlockNum` | Count of FLD1 field blocks |
| 0x05 | `u8` | `keyBlockNum` | Count of KFA1 keyframe blocks |
| 0x06 | `u8` | `tdb1Num` | Count of TDB1 texture database blocks |
| 0x07 | `u8` | `padding` | Reserved padding byte |
| - | `vector<u8>` | `rawHeader` | 0x20-byte JEFF header for JPAC1-00 |
| - | `vector<JpaBlock>` | `blocks` | Sub-blocks in this JPA resource |

---

### `JpaFile` (0x8 bytes)

Top-Level Asset Representation for standalone .jpa files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `JpaResource` | `resource` | Embedded particle resource |

---

### `JpcTexture` (0x20 bytes)

JPC Texture Block (0x20 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC section tag 'TEX1' |
| 0x04 | `u32` | `size` | Total block size including header |
| 0x08 | `u32` | `flags` | Flags / padding at offset 0x08 |
| 0x0C | `char[20]` | `nameArray` | Texture name (up to 20 ASCII chars) |
| - | `string` | `name` | Resolved texture name string |
| - | `vector<u8>` | `data` | ResTIMG / BTI texture payload |

---

### `JpcHeader` (0x8 bytes)

JPC Particle Container File Header (0x08 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Magic identifier 'JPAC' (0x4A504143) |
| 0x04 | `u32` | `version` | Version identifier '2-10' (0x322D3130) |

---

### `JpcFile` (0x8 bytes)

Top-Level Asset Representation for .jpc particle container files.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `magic` | Magic identifier 'JPAC' (0x4A504143) |
| 0x04 | `u32` | `version` | Version identifier '2-10' (0x322D3130) |
| - | `vector<JpaResource>` | `particles` | List of particle resources (.jpa) |
| - | `vector<JpcTexture>` | `textures` | List of texture blocks (TEX1) |

---
