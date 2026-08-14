#pragma once

/**
 * @file jpc.hpp
 *
 * Data model and reader/writer for Nintendo JSystem JPC particle container and JPA particle formats.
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

struct JpaBlock {
    uint32_t tag = 0;                       // FourCC tag ('FLD1', 'KFA1', 'BEM1', 'BSP1', 'ESP1', 'SSP1', 'ETX1', 'TDB1')
    uint32_t size = 0;                      // Block size including 8-byte header
    std::vector<uint8_t> data;              // Raw block payload excluding 8-byte header
};

struct JpaResource {
    uint16_t resourceId = 0;                // User index / particle effect ID
    uint16_t numBlocks = 0;                 // Number of sub-blocks
    uint8_t fieldBlockNum = 0;              // Count of FLD1 blocks
    uint8_t keyBlockNum = 0;                // Count of KFA1 blocks
    uint8_t tdb1Num = 0;                    // Count of TDB1 blocks
    uint8_t padding = 0;                    // Reserved padding byte
    std::vector<JpaBlock> blocks;           // Sub-blocks in this JPA resource
};

class JpaFile : public esfa::interface::ParsedAsset {
public:
    JpaResource resource;
};

struct JpcTexture {
    uint32_t tag = 0x54455831;              // 'TEX1'
    uint32_t size = 0;                      // Total block size including 8-byte header
    uint32_t flags = 0;                     // 4 bytes flags/padding at offset 0x08
    std::string name;                       // Texture name (up to 20 chars at offset 0x0C)
    std::vector<uint8_t> data;              // ResTIMG / BTI texture payload starting at offset 0x20
};

class JpcFile : public esfa::interface::ParsedAsset {
public:
    uint32_t magic = 0x4A504143;            // 'JPAC'
    uint32_t version = 0x322D3130;          // '2-10'
    std::vector<JpaResource> particles;     // List of particle resources (.jpa)
    std::vector<JpcTexture> textures;       // List of texture blocks (TEX1)
};

void RegisterJpc(esfa::interface::Registry& registry);
void RegisterJpa(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
