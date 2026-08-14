#pragma once

/**
 * @file bmd.hpp
 *
 * Data model and reader/writer for Nintendo J3D BMD and BDL 3D model formats.
 *
 * References:
 *  - https://wiki.cloudmodding.com/zgcn/BMD_and_BDL
 *  - JSystem J3DGraphLoader (J3DModelLoader.h, J3DModelFileData)
 */

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

struct BmdFileHeader {
    uint32_t magic1 = 0;                    // 'J3D2' (0x4A334432)
    uint32_t magic2 = 0;                    // 'bmd3', 'bmd2', 'bdl4', 'bdl3'
    uint32_t fileSize = 0;                  // Total file size in bytes
    uint32_t blockNum = 0;                  // Number of blocks in file
    uint8_t svnRevision[16] = {0};          // 16 bytes SVD revision or padding
};

struct BmdBlock {
    uint32_t tag = 0;                       // FourCC tag (such as 'INF1', 'VTX1', 'JNT1', 'SHP1', 'MAT3', 'TEX1')
    uint32_t size = 0;                      // Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              // Raw block payload excluding 8-byte header
};

class BmdFile : public esfa::interface::ParsedAsset {
public:
    BmdFileHeader header;
    std::vector<BmdBlock> blocks;
};

void RegisterBmd(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
