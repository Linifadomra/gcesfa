#pragma once

/**
 * @file bck.hpp
 *
 * Data model and reader/writer for Nintendo J3D BCK joint transformation animation format.
 *
 * References:
 *  - https://github.com/LordNed/J3D-Model-Viewer
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTransformKeyData)
 */

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

struct BckFileHeader {
    uint32_t magic1 = 0;                    // 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    // 'bck1' (0x62636B31) or 'bck0'
    uint32_t fileSize = 0;                  // Total file size in bytes
    uint32_t blockNum = 0;                  // Number of blocks in file (typically 1: 'ANK1')
    uint8_t svnRevision[16] = {0};          // 16 bytes SVD revision or padding
};

struct BckBlock {
    uint32_t tag = 0;                       // FourCC tag (such as 'ANK1')
    uint32_t size = 0;                      // Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              // Raw block payload excluding 8-byte header
};

class BckFile : public esfa::interface::ParsedAsset {
public:
    BckFileHeader header;
    std::vector<BckBlock> blocks;
};

void RegisterBck(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
