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

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// J3D Animation File Header (0x20 bytes).
struct BrkFileHeader {
    uint32_t magic1 = 0;                    ///< Magic identifier 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    ///< Sub-type identifier 'brk1' (0x62726B31) or 'brk0'
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockNum = 0;                  ///< Number of sections/blocks in file (typically 1: 'TRK1')
    std::array<uint8_t, 16> svnRevision{};  ///< SVR revision / alignment padding (16 bytes)
};

// J3D Animation Section Block (0x08 bytes).
struct BrkBlock {
    uint32_t tag = 0;                       ///< FourCC section tag (such as 'TRK1')
    uint32_t size = 0;                      ///< Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              ///< Raw block payload excluding 8-byte header
};

// Top-Level Asset Representation for .brk files.
class BrkFile : public esfa::interface::ParsedAsset {
public:
    BrkFileHeader header;                   ///< File header (0x20 bytes)
    std::vector<BrkBlock> blocks;           ///< Animation data blocks
    std::vector<uint8_t> trailing;          ///< Bytes following the final block (padding)
};

void RegisterBrk(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
