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
 *  - JSystem JParticle (JPAResourceLoader.h, JPAResourceManager.h, JPATexture.h)
 */

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// JPA Particle Section Block (0x08 bytes).
struct JpaBlock {
    uint32_t tag = 0;                       ///< FourCC tag ('FLD1', 'KFA1', 'BEM1', 'BSP1', 'ESP1', 'SSP1', 'ETX1', 'TDB1')
    uint32_t size = 0;                      ///< Block size including 8-byte header
    std::vector<uint8_t> data;              ///< Raw block payload excluding 8-byte header
};

// JPA Particle Resource Header.
struct JpaResource {
    uint16_t resourceId = 0;                ///< User index / particle effect ID
    uint16_t numBlocks = 0;                 ///< Number of sub-blocks in resource
    uint8_t fieldBlockNum = 0;              ///< Count of FLD1 field blocks
    uint8_t keyBlockNum = 0;                ///< Count of KFA1 keyframe blocks
    uint8_t tdb1Num = 0;                    ///< Count of TDB1 texture database blocks
    uint8_t padding = 0;                    ///< Reserved padding byte
    std::vector<uint8_t> rawHeader;         ///< 0x20-byte JEFF header for JPAC1-00
    std::vector<JpaBlock> blocks;           ///< Sub-blocks in this JPA resource
};

// Top-Level Asset Representation for standalone .jpa files.
class JpaFile : public esfa::interface::ParsedAsset {
public:
    JpaResource resource;                   ///< Embedded particle resource
};

// JPC Texture Block (0x20 bytes).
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
