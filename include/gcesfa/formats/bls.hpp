#pragma once

/**
 * @file bls.hpp
 *
 * Data model and reader/writer for Nintendo J3D BLS cluster deformation format.
 *
 * References:
 *  - https://mkdd.org/wiki/BLS_(File_Format)
 *  - JSystem J3DGraphLoader (J3DClusterLoader.h, J3DSkinDeform.h)
 */

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

struct BlsFileHeader {
    uint32_t magic1 = 0;                    // 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    // 'bls1' (0x626C7331) or 'bls0' / 'bls2'
    uint32_t fileSize = 0;                  // Total file size in bytes
    uint32_t blockNum = 0;                  // Number of blocks in file (typically 1: 'CLS1')
    uint8_t svnRevision[16] = {0};          // 16 bytes SVD revision or padding
};

struct BlsBlock {
    uint32_t tag = 0;                       // FourCC tag (such as 'CLS1')
    uint32_t size = 0;                      // Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              // Raw block payload excluding 8-byte header
};

class BlsFile : public esfa::interface::ParsedAsset {
public:
    BlsFileHeader header;
    std::vector<BlsBlock> blocks;
};

void RegisterBls(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
