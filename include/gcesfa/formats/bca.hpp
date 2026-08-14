#pragma once

/**
 * @file bca.hpp
 *
 * Data model and reader/writer for Nintendo J3D BCA full joint animation format.
 *
 * References:
 *  - https://mkdd.org/wiki/BCA_(File_Format)
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTransformFull)
 */

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

struct BcaFileHeader {
    uint32_t magic1 = 0;                    // 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    // 'bca1' (0x62636131) or 'bca0'
    uint32_t fileSize = 0;                  // Total file size in bytes
    uint32_t blockNum = 0;                  // Number of blocks in file (typically 1: 'ANF1')
    uint8_t svnRevision[16] = {0};          // 16 bytes SVD revision or padding
};

struct BcaBlock {
    uint32_t tag = 0;                       // FourCC tag (such as 'ANF1')
    uint32_t size = 0;                      // Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              // Raw block payload excluding 8-byte header
};

class BcaFile : public esfa::interface::ParsedAsset {
public:
    BcaFileHeader header;
    std::vector<BcaBlock> blocks;
};

void RegisterBca(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
