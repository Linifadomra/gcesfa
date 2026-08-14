#pragma once

/**
 * @file bpk.hpp
 *
 * Data model and reader/writer for Nintendo J3D BPK material color animation format.
 *
 * References:
 *  - https://mkdd.org/wiki/BPK_(File_Format)
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmColorKey)
 */

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

struct BpkFileHeader {
    uint32_t magic1 = 0;                    // 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    // 'bpk1' (0x62706B31) or 'bpk0'
    uint32_t fileSize = 0;                  // Total file size in bytes
    uint32_t blockNum = 0;                  // Number of blocks in file (typically 1: 'PAK1')
    uint8_t svnRevision[16] = {0};          // 16 bytes SVD revision or padding
};

struct BpkBlock {
    uint32_t tag = 0;                       // FourCC tag (such as 'PAK1')
    uint32_t size = 0;                      // Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              // Raw block payload excluding 8-byte header
};

class BpkFile : public esfa::interface::ParsedAsset {
public:
    BpkFileHeader header;
    std::vector<BpkBlock> blocks;
};

void RegisterBpk(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
