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
- JSystem JParticle (JPAResourceLoader.h, JPADynamicsBlock.h, JPAFieldBlock.h, JPAKeyBlock.h)

## Structure Specifications

### `JpaDynamicsBlock` (0x7C bytes)

BEM1: Emitter Dynamics Block (0x7C bytes total, 0x74 payload).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC tag 'BEM1' |
| 0x04 | `u32` | `size` | Block size including the 8-byte header |
| 0x08 | `u32` | `flags` | Emitter behaviour flags |
| 0x0C | `u32` | `resUserWork` | User work value forwarded to emit callbacks |
| 0x10 | `f32[3]` | `emitterScale` | Emitter scale (X, Y, Z) |
| 0x1C | `f32[3]` | `emitterTranslate` | Emitter translation (X, Y, Z) |
| 0x28 | `f32[3]` | `emitterDirection` | Emitter direction (X, Y, Z) |
| 0x34 | `f32` | `initialVelOmni` | Omni-directional initial velocity |
| 0x38 | `f32` | `initialVelAxis` | Axis-aligned initial velocity |
| 0x3C | `f32` | `initialVelRndm` | Initial velocity randomisation |
| 0x40 | `f32` | `initialVelDir` | Directional initial velocity |
| 0x44 | `f32` | `spread` | Initial velocity spread angle |
| 0x48 | `f32` | `initialVelRatio` | Initial velocity ratio relative to emitter |
| 0x4C | `f32` | `rate` | Particle spawn rate |
| 0x50 | `f32` | `rateRndm` | Spawn rate randomisation |
| 0x54 | `f32` | `lifeTimeRndm` | Particle lifetime randomisation |
| 0x58 | `f32` | `volumeSweep` | Volume sweep angle |
| 0x5C | `f32` | `volumeMinRad` | Volume minimum radius |
| 0x60 | `f32` | `airResist` | Air resistance applied to particles |
| 0x64 | `f32` | `momentRndm` | Moment (angular velocity) randomisation |
| 0x68 | `s16[3]` | `emitterRot` | Emitter rotation (X, Y, Z) |
| 0x6E | `s16` | `maxFrame` | Maximum emitter frame |
| 0x70 | `s16` | `startFrame` | First frame on which emission begins |
| 0x72 | `s16` | `lifeTime` | Emitter lifetime in frames |
| 0x74 | `u16` | `volumeSize` | Volume size |
| 0x76 | `u16` | `divNumber` | Volume subdivision number |
| 0x78 | `u8` | `rateStep` | Frames between emission rate updates |
| 0x79 | `u8[3]` | `padding` | Trailing alignment padding |

---

### `JpaColorAnmKey` (0x6 bytes)

One colour-animation key: a frame index plus an RGBA colour.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `s16` | `index` | Key frame index |
| 0x02 | `u8[4]` | `color` | Key colour RGBA |

---

### `JpaBaseShapeBlock` (0x5C bytes)

BSP1: Base Shape Block. Fixed 0x34-byte header (+ optional animation tables).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC tag 'BSP1' |
| 0x04 | `u32` | `size` | Block size including the 8-byte header |
| 0x08 | `u32` | `flags` | Shape behaviour flags |
| 0x0C | `s16` | `prmClrAnmOffset` | Block-relative offset of the primary colour animation table (0 = none) |
| 0x0E | `s16` | `envClrAnmOffset` | Block-relative offset of the environment colour animation table (0 = none) |
| 0x10 | `f32` | `baseSizeX` | Base particle width |
| 0x14 | `f32` | `baseSizeY` | Base particle height |
| 0x18 | `u16` | `blendModeCfg` | Packed blend / logic-op configuration |
| 0x1A | `u8` | `alphaCompareCfg` | Packed alpha-compare configuration |
| 0x1B | `u8` | `alphaRef0` | Alpha compare reference 0 |
| 0x1C | `u8` | `alphaRef1` | Alpha compare reference 1 |
| 0x1D | `u8` | `zModeCfg` | Packed Z-mode configuration |
| 0x1E | `u8` | `texFlg` | Texture animation flags |
| 0x1F | `u8` | `texAnmKeyNum` | Number of texture animation keys |
| 0x20 | `u8` | `texIdx` | Base texture index |
| 0x21 | `u8` | `clrFlg` | Colour animation flags |
| 0x22 | `u8` | `prmAnmKeyNum` | Number of primary colour animation keys |
| 0x23 | `u8` | `envAnmKeyNum` | Number of environment colour animation keys |
| 0x24 | `s16` | `clrAnmFrmMax` | Colour animation frame maximum |
| 0x26 | `u8[4]` | `prmColor` | Primary (base) colour RGBA |
| 0x2A | `u8[4]` | `envColor` | Environment colour RGBA |
| 0x2E | `u8` | `anmRndm` | Animation loop offset randomisation value |
| 0x2F | `u8` | `clrAnmRndmMask` | Colour animation loop offset mask |
| 0x30 | `u8` | `texAnmRndmMask` | Texture animation loop offset mask |
| 0x31 | `u8[3]` | `headerPadding` | Padding after the fixed header (before optional tables) |
| 0x34 | `f32[10]` | `texCrdMtxAnm` | Texture coordinate SRT animation table (valid when flags bit 24 is set) |
| - | `vector<JpaColorAnmKey>` | `prmClrAnm` | Primary colour animation keys |
| - | `vector<JpaColorAnmKey>` | `envClrAnm` | Environment colour animation keys |

---

### `JpaExtraShapeBlock` (0x60 bytes)

ESP1: Extra Shape Block (0x60 bytes total, 0x58 payload).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC tag 'ESP1' |
| 0x04 | `u32` | `size` | Block size including the 8-byte header |
| 0x08 | `u32` | `flags` | Extra shape behaviour flags |
| 0x0C | `f32` | `scaleInTiming` | Scale-in timing |
| 0x10 | `f32` | `scaleOutTiming` | Scale-out timing |
| 0x14 | `f32` | `scaleInValueX` | Scale-in X value |
| 0x18 | `f32` | `scaleOutValueX` | Scale-out X value |
| 0x1C | `f32` | `scaleInValueY` | Scale-in Y value |
| 0x20 | `f32` | `scaleOutValueY` | Scale-out Y value |
| 0x24 | `f32` | `scaleOutRandom` | Scale-out randomisation |
| 0x28 | `s16` | `scaleAnmCycleX` | Scale animation cycle count X |
| 0x2A | `s16` | `scaleAnmCycleY` | Scale animation cycle count Y |
| 0x2C | `f32` | `alphaInTiming` | Alpha fade-in timing |
| 0x30 | `f32` | `alphaOutTiming` | Alpha fade-out timing |
| 0x34 | `f32` | `alphaInValue` | Alpha fade-in value |
| 0x38 | `f32` | `alphaBaseValue` | Base alpha value |
| 0x3C | `f32` | `alphaOutValue` | Alpha fade-out value |
| 0x40 | `f32` | `alphaWaveFrequency` | Alpha flicker frequency |
| 0x44 | `f32` | `alphaWaveRandom` | Alpha flicker randomisation |
| 0x48 | `f32` | `alphaWaveAmplitude` | Alpha flicker amplitude |
| 0x4C | `f32` | `rotateAngle` | Initial rotation angle |
| 0x50 | `f32` | `rotateAngleRandom` | Rotation angle randomisation |
| 0x54 | `f32` | `rotateSpeed` | Rotation speed |
| 0x58 | `f32` | `rotateSpeedRandom` | Rotation speed randomisation |
| 0x5C | `f32` | `rotateDirection` | Rotation direction |

---

### `JpaChildShapeBlock` (0x48 bytes)

SSP1: Child Shape Block (0x48 bytes total, 0x40 payload).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC tag 'SSP1' |
| 0x04 | `u32` | `size` | Block size including the 8-byte header |
| 0x08 | `u32` | `flags` | Child shape behaviour flags |
| 0x0C | `f32` | `posRndm` | Child spawn position randomisation |
| 0x10 | `f32` | `baseVel` | Child base velocity |
| 0x14 | `f32` | `baseVelRndm` | Child base velocity randomisation |
| 0x18 | `f32` | `velInfRate` | Velocity inheritance rate |
| 0x1C | `f32` | `gravity` | Gravity applied to children |
| 0x20 | `f32` | `scaleX` | Child scale X |
| 0x24 | `f32` | `scaleY` | Child scale Y |
| 0x28 | `f32` | `inheritScale` | Scale inheritance rate |
| 0x2C | `f32` | `inheritAlpha` | Alpha inheritance rate |
| 0x30 | `f32` | `inheritRGB` | Colour inheritance rate |
| 0x34 | `u8[4]` | `prmColor` | Child primary colour RGBA |
| 0x38 | `u8[4]` | `envColor` | Child environment colour RGBA |
| 0x3C | `f32` | `timing` | Child spawn timing |
| 0x40 | `s16` | `life` | Child lifetime |
| 0x42 | `s16` | `rate` | Child spawn rate |
| 0x44 | `u8` | `step` | Child rate frame step |
| 0x45 | `u8` | `texIdx` | Child texture index |
| 0x46 | `s16` | `rotSpeed` | Child initial rotation speed |

---

### `JpaExTexShapeBlock` (0x28 bytes)

ETX1: External Texture Shape Block (0x28 bytes total, 0x20 payload).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC tag 'ETX1' |
| 0x04 | `u32` | `size` | Block size including the 8-byte header |
| 0x08 | `u32` | `flags` | External texture behaviour flags |
| 0x0C | `s8` | `expScale` | Indirect texture exponent scale |
| 0x0D | `s8` | `indTexIdx` | Indirect texture index |
| 0x0E | `s8` | `secTexIdx` | Secondary texture index |
| 0x0F | `u8` | `padding` | Trailing alignment padding |

---

### `JpaFieldBlock` (0x44 bytes)

FLD1: Field Block (0x44 bytes total, 0x3C payload).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC tag 'FLD1' |
| 0x04 | `u32` | `size` | Block size including the 8-byte header |
| 0x08 | `u32` | `flags` | Field type (bits 0-3) and flags |
| 0x0C | `f32[3]` | `pos` | Field position (X, Y, Z) |
| 0x18 | `f32[3]` | `dir` | Field direction (X, Y, Z) |
| 0x24 | `f32` | `mag` | Field magnitude |
| 0x28 | `f32` | `magRndm` | Field magnitude randomisation |
| 0x2C | `f32` | `val1` | Field-specific parameter 1 |
| 0x30 | `f32` | `fadeInTime` | Field fade-in time |
| 0x34 | `f32` | `fadeOutTime` | Field fade-out time |
| 0x38 | `f32` | `enTime` | Field enable time |
| 0x3C | `f32` | `disTime` | Field disable time |
| 0x40 | `u8` | `cycle` | Field cycle count |
| 0x41 | `u8[3]` | `padding` | Trailing alignment padding |

---

### `JpaKeyBlock` (0xC bytes)

KFA1: Keyframe Animation Block (variable size).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC tag 'KFA1' |
| 0x04 | `u32` | `size` | Block size including the 8-byte header |
| 0x08 | `u8` | `keyType` | Animation parameter id |
| 0x09 | `u8` | `keyNum` | Number of keyframes |
| 0x0A | `u8` | `field0A` | Unused byte at offset 0x0A |
| 0x0B | `u8` | `isLoop` | Non-zero when the animation loops |
| - | `vector<f32[4]>` | `keys` | Keyframes; each is (frame, value, in-tangent, out-tangent) |

---

### `JpaTextureIndexBlock` (0x4 bytes)

TDB1: Texture Index Database Block (variable size, padded to 4 bytes).

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC tag 'TDB1' |
| 0x04 | `u32` | `size` | Block size including the 8-byte header |
| - | `vector<u16>` | `indices` | Texture indices used by the emitter (count from the resource header) |
| - | `vector<u8>` | `padding` | Trailing alignment padding after the index list |

---

### `JpaGenericBlock` (0x8 bytes)

Generic JPA sub-block

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC tag |
| 0x04 | `u32` | `size` | Block size including the 8-byte header |
| - | `vector<u8>` | `data` | Raw block payload excluding the 8-byte header |

---

### `JpaBlock` (0x210 bytes)

One decoded JPA sub-block; exactly one typed member is valid, selected by kind.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u32` | `tag` | FourCC tag |
| 0x04 | `u32` | `size` | Block size including the 8-byte header |
| 0x08 | `JpaBlockKind` | `kind` | Decoded block discriminator |
| 0x0C | `JpaDynamicsBlock` | `bem1` | Emitter dynamics (kind == Bem1) |
| 0x88 | `JpaBaseShapeBlock` | `bsp1` | Base shape (kind == Bsp1) |
| 0xE4 | `JpaExtraShapeBlock` | `esp1` | Extra shape (kind == Esp1) |
| 0x144 | `JpaChildShapeBlock` | `ssp1` | Child shape (kind == Ssp1) |
| 0x18C | `JpaExTexShapeBlock` | `etx1` | External texture shape (kind == Etx1) |
| 0x1B4 | `JpaFieldBlock` | `fld1` | Field (kind == Fld1) |
| 0x1F8 | `JpaKeyBlock` | `kfa1` | Keyframe animation (kind == Kfa1) |
| 0x204 | `JpaTextureIndexBlock` | `tdb1` | Texture index database (kind == Tdb1) |
| 0x208 | `JpaGenericBlock` | `generic` | Unknown/raw block (kind == Generic) |

---

### `JpaResource` (0x8 bytes)

JPA Particle Resource Header.

| Offset | Type | Name | Description |
|--------|------|------|-------------|
| 0x00 | `u16` | `resourceId` | User index / particle effect ID |
| 0x02 | `u16` | `numBlocks` | Number of sub-blocks in resource |
| 0x04 | `u8` | `fieldBlockNum` | Count of FLD1 field blocks |
| 0x05 | `u8` | `keyBlockNum` | Count of KFA1 keyframe blocks |
| 0x06 | `u8` | `tdb1Num` | Number of texture indices (texNum) in the TDB1 block |
| 0x07 | `u8` | `padding` | Reserved padding byte |
| - | `vector<u8>` | `rawHeader` | 0x20-byte JEFF header for JPAC1-00 |
| - | `vector<JpaBlock>` | `blocks` | Sub-blocks in this JPA resource |

---

### `JpcTexture` (0x20 bytes)

JPC Texture Block (0x20-byte header + ResTIMG payload).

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
