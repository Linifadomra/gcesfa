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

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// J3D Animation File Header (0x20 bytes).
struct BpkFileHeader {
    uint32_t magic1 = 0;                    ///< Magic identifier 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    ///< Sub-type identifier 'bpk1' (0x62706B31) or 'bpk0'
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockNum = 0;                  ///< Number of sections/blocks in file (typically 1: 'PAK1')
    std::array<uint8_t, 16> svnRevision{};  ///< SVR revision / alignment padding (16 bytes)
};

// J3D Animation Section Block (0x08 bytes).
struct BpkBlock {
    uint32_t tag = 0;                       ///< FourCC section tag (such as 'PAK1')
    uint32_t size = 0;                      ///< Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              ///< Raw block payload excluding 8-byte header
};

// Top-Level Asset Representation for .bpk files.
class BpkFile : public esfa::interface::ParsedAsset {
public:
    BpkFileHeader header;                   ///< File header (0x20 bytes)
    std::vector<BpkBlock> blocks;           ///< Animation data blocks
    std::vector<uint8_t> trailing;          ///< Bytes following the final block (padding)
};

void RegisterBpk(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
