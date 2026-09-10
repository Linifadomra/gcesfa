#pragma once

/**
 * @file jpc.hpp
 *
 * Data model and reader/writer for Nintendo JSystem JPC particle container and JPA particle formats.
 *
 * ## Version Overview
 *
 * | Game | Version / Magic | Header Size | Description |
 * |------|-----------------|-------------|-------------|
 * | Super Mario Sunshine | `JEFFjpa1` | 0x20 | Early standalone JPA |
 * | The Legend of Zelda: The Wind Waker | `JPAC1-00` | 0x20 | 0x20-byte JEFF particle sub-headers |
 * | Pikmin 2 | `JPAC1-00` / `JPAC2-10` | 0x20 / 0x10 | `JPAC1-00` effects (`eff_*.jpc`), tools support `2-10` |
 * | Mario Kart: Double Dash!!, The Legend of Zelda: Twilight Princess, Super Mario Galaxy, Super Mario Galaxy 2 | `JPAC2-10` | 0x10 | Compact 8-byte particle sub-headers |
 * | The Legend of Zelda: Skyward Sword | `JPAC2-11` | 0x10 | Minor revision |
 *
 * References:
 *  - https://github.com/LagoLunatic/GCFT
 *  - JSystem JParticle (JPAResourceLoader.h, JPADynamicsBlock.h, JPAFieldBlock.h, JPAKeyBlock.h)
 */

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// Discriminator for the decoded JPA sub-block payloads.
enum class JpaBlockKind {
    Bem1,    ///< Emitter dynamics block
    Bsp1,    ///< Base shape block
    Esp1,    ///< Extra shape block
    Ssp1,    ///< Child shape block
    Etx1,    ///< External (indirect) texture shape block
    Fld1,    ///< Field (force) block
    Kfa1,    ///< Keyframe animation block
    Tdb1,    ///< Texture index database block
    Generic, ///< Unrecognised/raw sub-block
};

// BEM1: Emitter Dynamics Block (0x7C bytes total, 0x74 payload).
struct JpaDynamicsBlock {
    uint32_t tag = 0x42454D31;                     ///< FourCC tag 'BEM1'
    uint32_t size = 0x7C;                          ///< Block size including the 8-byte header
    uint32_t flags = 0;                            ///< Emitter behaviour flags
    uint32_t resUserWork = 0;                      ///< User work value forwarded to emit callbacks
    std::array<float, 3> emitterScale{1, 1, 1};    ///< Emitter scale (X, Y, Z)
    std::array<float, 3> emitterTranslate{0, 0, 0};///< Emitter translation (X, Y, Z)
    std::array<float, 3> emitterDirection{0, 0, 0};///< Emitter direction (X, Y, Z)
    float initialVelOmni = 0.0f;                   ///< Omni-directional initial velocity
    float initialVelAxis = 0.0f;                   ///< Axis-aligned initial velocity
    float initialVelRndm = 0.0f;                   ///< Initial velocity randomisation
    float initialVelDir = 0.0f;                    ///< Directional initial velocity
    float spread = 0.0f;                           ///< Initial velocity spread angle
    float initialVelRatio = 0.0f;                  ///< Initial velocity ratio relative to emitter
    float rate = 0.0f;                             ///< Particle spawn rate
    float rateRndm = 0.0f;                         ///< Spawn rate randomisation
    float lifeTimeRndm = 0.0f;                     ///< Particle lifetime randomisation
    float volumeSweep = 0.0f;                      ///< Volume sweep angle
    float volumeMinRad = 0.0f;                     ///< Volume minimum radius
    float airResist = 0.0f;                        ///< Air resistance applied to particles
    float momentRndm = 0.0f;                       ///< Moment (angular velocity) randomisation
    std::array<int16_t, 3> emitterRot{0, 0, 0};    ///< Emitter rotation (X, Y, Z)
    int16_t maxFrame = 0;                          ///< Maximum emitter frame
    int16_t startFrame = 0;                        ///< First frame on which emission begins
    int16_t lifeTime = 0;                          ///< Emitter lifetime in frames
    uint16_t volumeSize = 0;                       ///< Volume size
    uint16_t divNumber = 0;                        ///< Volume subdivision number
    uint8_t rateStep = 0;                          ///< Frames between emission rate updates
    std::array<uint8_t, 3> padding{};              ///< Trailing alignment padding
};

// One colour-animation key: a frame index plus an RGBA colour.
struct JpaColorAnmKey {
    int16_t index = 0;                             ///< Key frame index
    std::array<uint8_t, 4> color{0, 0, 0, 255};    ///< Key colour RGBA
};

// BSP1: Base Shape Block. Fixed 0x34-byte header (+ optional animation tables).
struct JpaBaseShapeBlock {
    uint32_t tag = 0x42535031;                     ///< FourCC tag 'BSP1'
    uint32_t size = 0;                             ///< Block size including the 8-byte header
    uint32_t flags = 0;                            ///< Shape behaviour flags
    int16_t prmClrAnmOffset = 0;                   ///< Block-relative offset of the primary colour animation table (0 = none)
    int16_t envClrAnmOffset = 0;                   ///< Block-relative offset of the environment colour animation table (0 = none)
    float baseSizeX = 1.0f;                        ///< Base particle width
    float baseSizeY = 1.0f;                        ///< Base particle height
    uint16_t blendModeCfg = 0;                     ///< Packed blend / logic-op configuration
    uint8_t alphaCompareCfg = 0;                   ///< Packed alpha-compare configuration
    uint8_t alphaRef0 = 0;                         ///< Alpha compare reference 0
    uint8_t alphaRef1 = 0;                         ///< Alpha compare reference 1
    uint8_t zModeCfg = 0;                          ///< Packed Z-mode configuration
    uint8_t texFlg = 0;                            ///< Texture animation flags
    uint8_t texAnmKeyNum = 0;                      ///< Number of texture animation keys
    uint8_t texIdx = 0;                            ///< Base texture index
    uint8_t clrFlg = 0;                            ///< Colour animation flags
    uint8_t prmAnmKeyNum = 0;                      ///< Number of primary colour animation keys
    uint8_t envAnmKeyNum = 0;                      ///< Number of environment colour animation keys
    int16_t clrAnmFrmMax = 0;                      ///< Colour animation frame maximum
    std::array<uint8_t, 4> prmColor{0, 0, 0, 255}; ///< Primary (base) colour RGBA
    std::array<uint8_t, 4> envColor{0, 0, 0, 255}; ///< Environment colour RGBA
    uint8_t anmRndm = 0;                           ///< Animation loop offset randomisation value
    uint8_t clrAnmRndmMask = 0;                    ///< Colour animation loop offset mask
    uint8_t texAnmRndmMask = 0;                    ///< Texture animation loop offset mask
    std::array<uint8_t, 3> headerPadding{};        ///< Padding after the fixed header (before optional tables)
    std::array<float, 10> texCrdMtxAnm{};          ///< Texture coordinate SRT animation table (valid when flags bit 24 is set)
    std::vector<JpaColorAnmKey> prmClrAnm;         ///< Primary colour animation keys
    std::vector<JpaColorAnmKey> envClrAnm;         ///< Environment colour animation keys
};

// ESP1: Extra Shape Block (0x60 bytes total, 0x58 payload).
struct JpaExtraShapeBlock {
    uint32_t tag = 0x45535031;                     ///< FourCC tag 'ESP1'
    uint32_t size = 0x60;                          ///< Block size including the 8-byte header
    uint32_t flags = 0;                            ///< Extra shape behaviour flags
    float scaleInTiming = 0.0f;                    ///< Scale-in timing
    float scaleOutTiming = 0.0f;                   ///< Scale-out timing
    float scaleInValueX = 1.0f;                    ///< Scale-in X value
    float scaleOutValueX = 1.0f;                   ///< Scale-out X value
    float scaleInValueY = 1.0f;                    ///< Scale-in Y value
    float scaleOutValueY = 1.0f;                   ///< Scale-out Y value
    float scaleOutRandom = 0.0f;                   ///< Scale-out randomisation
    int16_t scaleAnmCycleX = 0;                    ///< Scale animation cycle count X
    int16_t scaleAnmCycleY = 0;                    ///< Scale animation cycle count Y
    float alphaInTiming = 0.0f;                    ///< Alpha fade-in timing
    float alphaOutTiming = 0.0f;                   ///< Alpha fade-out timing
    float alphaInValue = 1.0f;                     ///< Alpha fade-in value
    float alphaBaseValue = 1.0f;                   ///< Base alpha value
    float alphaOutValue = 0.0f;                    ///< Alpha fade-out value
    float alphaWaveFrequency = 0.0f;               ///< Alpha flicker frequency
    float alphaWaveRandom = 0.0f;                  ///< Alpha flicker randomisation
    float alphaWaveAmplitude = 0.0f;               ///< Alpha flicker amplitude
    float rotateAngle = 0.0f;                      ///< Initial rotation angle
    float rotateAngleRandom = 0.0f;                ///< Rotation angle randomisation
    float rotateSpeed = 0.0f;                      ///< Rotation speed
    float rotateSpeedRandom = 0.0f;                ///< Rotation speed randomisation
    float rotateDirection = 0.0f;                  ///< Rotation direction
};

// SSP1: Child Shape Block (0x48 bytes total, 0x40 payload).
struct JpaChildShapeBlock {
    uint32_t tag = 0x53535031;                     ///< FourCC tag 'SSP1'
    uint32_t size = 0x48;                          ///< Block size including the 8-byte header
    uint32_t flags = 0;                            ///< Child shape behaviour flags
    float posRndm = 0.0f;                          ///< Child spawn position randomisation
    float baseVel = 0.0f;                          ///< Child base velocity
    float baseVelRndm = 0.0f;                      ///< Child base velocity randomisation
    float velInfRate = 0.0f;                       ///< Velocity inheritance rate
    float gravity = 0.0f;                          ///< Gravity applied to children
    float scaleX = 1.0f;                           ///< Child scale X
    float scaleY = 1.0f;                           ///< Child scale Y
    float inheritScale = 0.0f;                     ///< Scale inheritance rate
    float inheritAlpha = 0.0f;                     ///< Alpha inheritance rate
    float inheritRGB = 0.0f;                       ///< Colour inheritance rate
    std::array<uint8_t, 4> prmColor{0, 0, 0, 255}; ///< Child primary colour RGBA
    std::array<uint8_t, 4> envColor{0, 0, 0, 255}; ///< Child environment colour RGBA
    float timing = 0.0f;                           ///< Child spawn timing
    int16_t life = 0;                              ///< Child lifetime
    int16_t rate = 0;                              ///< Child spawn rate
    uint8_t step = 0;                              ///< Child rate frame step
    uint8_t texIdx = 0;                            ///< Child texture index
    int16_t rotSpeed = 0;                          ///< Child initial rotation speed
};

// ETX1: External Texture Shape Block (0x28 bytes total, 0x20 payload).
struct JpaExTexShapeBlock {
    uint32_t tag = 0x45545831;                                                 ///< FourCC tag 'ETX1'
    uint32_t size = 0x28;                                                      ///< Block size including the 8-byte header
    uint32_t flags = 0;                                                        ///< External texture behaviour flags
    std::array<std::array<float, 3>, 2> indTexMtx{{{{1, 0, 0}}, {{0, 1, 0}}}}; ///< Indirect texture 2x3 matrices
    int8_t expScale = 0;                                                       ///< Indirect texture exponent scale
    int8_t indTexIdx = 0;                                                      ///< Indirect texture index
    int8_t secTexIdx = 0;                                                      ///< Secondary texture index
    uint8_t padding = 0;                                                       ///< Trailing alignment padding
};

// FLD1: Field Block (0x44 bytes total, 0x3C payload).
struct JpaFieldBlock {
    uint32_t tag = 0x464C4431;                     ///< FourCC tag 'FLD1'
    uint32_t size = 0x44;                          ///< Block size including the 8-byte header
    uint32_t flags = 0;                            ///< Field type (bits 0-3) and flags
    std::array<float, 3> pos{0, 0, 0};             ///< Field position (X, Y, Z)
    std::array<float, 3> dir{0, 1, 0};             ///< Field direction (X, Y, Z)
    float mag = 0.0f;                              ///< Field magnitude
    float magRndm = 0.0f;                          ///< Field magnitude randomisation
    float val1 = 0.0f;                             ///< Field-specific parameter 1
    float fadeInTime = 0.0f;                       ///< Field fade-in time
    float fadeOutTime = 0.0f;                      ///< Field fade-out time
    float enTime = 0.0f;                           ///< Field enable time
    float disTime = 0.0f;                          ///< Field disable time
    uint8_t cycle = 0;                             ///< Field cycle count
    std::array<uint8_t, 3> padding{};              ///< Trailing alignment padding
};

// KFA1: Keyframe Animation Block (variable size).
struct JpaKeyBlock {
    uint32_t tag = 0x4B464131;                     ///< FourCC tag 'KFA1'
    uint32_t size = 0;                             ///< Block size including the 8-byte header
    uint8_t keyType = 0;                           ///< Animation parameter id
    uint8_t keyNum = 0;                            ///< Number of keyframes
    uint8_t field0A = 0;                           ///< Unused byte at offset 0x0A
    uint8_t isLoop = 0;                            ///< Non-zero when the animation loops
    std::vector<std::array<float, 4>> keys;        ///< Keyframes; each is (frame, value, in-tangent, out-tangent)
};

// TDB1: Texture Index Database Block (variable size, padded to 4 bytes).
struct JpaTextureIndexBlock {
    uint32_t tag = 0x54444231;                     ///< FourCC tag 'TDB1'
    uint32_t size = 0;                             ///< Block size including the 8-byte header
    std::vector<uint16_t> indices;                 ///< Texture indices used by the emitter (count from the resource header)
    std::vector<uint8_t> padding;                  ///< Trailing alignment padding after the index list
};

// Generic JPA sub-block
struct JpaGenericBlock {
    uint32_t tag = 0;                              ///< FourCC tag
    uint32_t size = 0;                             ///< Block size including the 8-byte header
    std::vector<uint8_t> data;                     ///< Raw block payload excluding the 8-byte header
};

// One decoded JPA sub-block; exactly one typed member is valid, selected by kind.
struct JpaBlock {
    uint32_t tag = 0;                              ///< FourCC tag
    uint32_t size = 0;                             ///< Block size including the 8-byte header
    JpaBlockKind kind = JpaBlockKind::Generic;     ///< Decoded block discriminator

    JpaDynamicsBlock bem1;                         ///< Emitter dynamics (kind == Bem1)
    JpaBaseShapeBlock bsp1;                        ///< Base shape (kind == Bsp1)
    JpaExtraShapeBlock esp1;                       ///< Extra shape (kind == Esp1)
    JpaChildShapeBlock ssp1;                       ///< Child shape (kind == Ssp1)
    JpaExTexShapeBlock etx1;                       ///< External texture shape (kind == Etx1)
    JpaFieldBlock fld1;                            ///< Field (kind == Fld1)
    JpaKeyBlock kfa1;                              ///< Keyframe animation (kind == Kfa1)
    JpaTextureIndexBlock tdb1;                     ///< Texture index database (kind == Tdb1)
    JpaGenericBlock generic;                       ///< Unknown/raw block (kind == Generic)
};

// JPA Particle Resource Header.
struct JpaResource {
    uint16_t resourceId = 0;                ///< User index / particle effect ID
    uint16_t numBlocks = 0;                 ///< Number of sub-blocks in resource
    uint8_t fieldBlockNum = 0;              ///< Count of FLD1 field blocks
    uint8_t keyBlockNum = 0;                ///< Count of KFA1 keyframe blocks
    uint8_t tdb1Num = 0;                    ///< Number of texture indices (texNum) in the TDB1 block
    uint8_t padding = 0;                    ///< Reserved padding byte
    std::vector<uint8_t> rawHeader;         ///< 0x20-byte JEFF header for JPAC1-00
    std::vector<JpaBlock> blocks;           ///< Sub-blocks in this JPA resource
};

// Top-Level Asset Representation for standalone .jpa files.
class JpaFile : public esfa::interface::ParsedAsset {
public:
    JpaResource resource;                   ///< Embedded particle resource
};

// JPC Texture Block (0x20-byte header + ResTIMG payload).
struct JpcTexture {
    uint32_t tag = 0x54455831;              ///< FourCC section tag 'TEX1'
    uint32_t size = 0;                      ///< Total block size including header
    uint32_t flags = 0;                     ///< Flags / padding at offset 0x08
    char nameArray[20] = {0};               ///< Texture name (up to 20 ASCII chars)
    std::string name;                       ///< Resolved texture name string
    std::vector<uint8_t> data;              ///< ResTIMG / BTI texture payload
};

// JPC Particle Container File Header (0x08 bytes).
struct JpcHeader {
    uint32_t magic = 0x4A504143;            ///< Magic identifier 'JPAC' (0x4A504143)
    uint32_t version = 0x322D3130;          ///< Version identifier '2-10' (0x322D3130)
};

// Top-Level Asset Representation for .jpc particle container files.
class JpcFile : public esfa::interface::ParsedAsset {
public:
    uint32_t magic = 0x4A504143;            ///< Magic identifier 'JPAC' (0x4A504143)
    uint32_t version = 0x322D3130;          ///< Version identifier '2-10' (0x322D3130)
    std::vector<JpaResource> particles;     ///< List of particle resources (.jpa)
    std::vector<JpcTexture> textures;       ///< List of texture blocks (TEX1)
};

void RegisterJpc(esfa::interface::Registry& registry);
void RegisterJpa(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
