#pragma once

/**
 * @file btp.hpp
 *
 * Data model and reader/writer for Nintendo J3D BTP texture pattern animation format.
 *
 * References:
 *  - https://wiki.cloudmodding.com/zgcn/BTP
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTexPattern)
 */

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

struct BtpFileHeader {
    uint32_t magic1 = 0;                    // 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    // 'btp1' (0x62747031) or 'btp0'
    uint32_t fileSize = 0;                  // Total file size in bytes
    uint32_t blockNum = 0;                  // Number of blocks in file (typically 1: 'TPT1')
    uint8_t svnRevision[16] = {0};          // 16 bytes SVD revision or padding
};

struct BtpBlock {
    uint32_t tag = 0;                       // FourCC tag (such as 'TPT1')
    uint32_t size = 0;                      // Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              // Raw block payload excluding 8-byte header
};

class BtpFile : public esfa::interface::ParsedAsset {
public:
    BtpFileHeader header;
    std::vector<BtpBlock> blocks;
};

void RegisterBtp(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
