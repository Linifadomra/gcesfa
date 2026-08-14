#pragma once

/**
 * @file btk.hpp
 *
 * Data model and reader/writer for Nintendo J3D BTK texture SRT animation format.
 *
 * References:
 *  - https://pikmintkb.com/wiki/BTK_file
 *  - https://github.com/LordNed/J3D-Model-Viewer
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTextureSRTKeyData)
 */

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

struct BtkFileHeader {
    uint32_t magic1 = 0;                    // 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    // 'btk1' (0x62746B31) or 'btk0'
    uint32_t fileSize = 0;                  // Total file size in bytes
    uint32_t blockNum = 0;                  // Number of blocks in file (typically 1: 'TTK1')
    uint8_t svnRevision[16] = {0};          // 16 bytes SVD revision or padding
};

struct BtkBlock {
    uint32_t tag = 0;                       // FourCC tag (such as 'TTK1')
    uint32_t size = 0;                      // Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              // Raw block payload excluding 8-byte header
};

class BtkFile : public esfa::interface::ParsedAsset {
public:
    BtkFileHeader header;
    std::vector<BtkBlock> blocks;
};

void RegisterBtk(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
