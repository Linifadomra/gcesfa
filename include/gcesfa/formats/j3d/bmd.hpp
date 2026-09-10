#pragma once

/**
 * @file bmd.hpp
 *
 * Data model and reader/writer for Nintendo J3D BMD and BDL 3D model formats.
 *
 * @warning The J3D material table shares the bmt extension with the RhythmLib
 * melody table, which has no magic.
 *
 * References:
 *  - https://wiki.cloudmodding.com/zgcn/BMD_and_BDL
 *  - JSystem J3DGraphLoader (J3DModelLoader.h, J3DModelFileData)
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// J3D 3D Model File Header (0x20 bytes).
struct BmdFileHeader {
    uint32_t magic1 = 0;                    ///< Magic identifier 'J3D2' (0x4A334432)
    uint32_t magic2 = 0;                    ///< Sub-type identifier 'bmd3', 'bmd2', 'bdl4', or 'bdl3'
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockNum = 0;                  ///< Number of sections/blocks in file
    std::array<uint8_t, 16> svnRevision{};  ///< SVR revision / alignment padding (16 bytes)
};

// J3D Model Section Block (0x08 bytes).
struct BmdBlock {
    uint32_t tag = 0;                       ///< FourCC section tag (such as 'INF1', 'VTX1', 'JNT1', 'SHP1', 'MAT3', 'TEX1')
    uint32_t size = 0;                      ///< Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              ///< Raw block payload excluding 8-byte header
};

// Top-Level Asset Representation for .bmd and .bdl files.
class BmdFile : public esfa::interface::ParsedAsset {
public:
    BmdFileHeader header;                   ///< File header (0x20 bytes)
    std::vector<BmdBlock> blocks;           ///< Model data blocks
    std::vector<uint8_t> trailing;          ///< Bytes following the final block (padding)
};

void RegisterBmd(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
