#pragma once

/**
 * @file brk.hpp
 *
 * Data model and reader/writer for Nintendo J3D BRK TEV color register animation format.
 *
 * References:
 *  - https://wiki.cloudmodding.com/zgcn/BRK
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTevRegKey)
 */

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

struct BrkFileHeader {
    uint32_t magic1 = 0;                    // 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    // 'brk1' (0x62726B31) or 'brk0'
    uint32_t fileSize = 0;                  // Total file size in bytes
    uint32_t blockNum = 0;                  // Number of blocks in file (typically 1: 'TRK1')
    uint8_t svnRevision[16] = {0};          // 16 bytes SVD revision or padding
};

struct BrkBlock {
    uint32_t tag = 0;                       // FourCC tag (such as 'TRK1')
    uint32_t size = 0;                      // Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              // Raw block payload excluding 8-byte header
};

class BrkFile : public esfa::interface::ParsedAsset {
public:
    BrkFileHeader header;
    std::vector<BrkBlock> blocks;
};

void RegisterBrk(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
