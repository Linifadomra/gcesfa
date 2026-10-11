#pragma once

/**
 * @file rlyt.hpp
 *
 * Data model and reader/writer for the NW4R RLYT (Revolution LaYouT).
 *
 * References:
 *  - https://mkwiiki.org/wiki/BRLYT_(File_Format)
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// File header (0x10 bytes).
struct RlytFileHeader {
    uint32_t signature = 0;   ///< File magic, 'RLYT'
    uint16_t byteOrder = 0;   ///< Byte order mark, 0xFEFF in big-endian files
    uint16_t version = 0;     ///< Format version
    uint32_t fileSize = 0;    ///< File length in bytes
    uint16_t headerSize = 0;  ///< Header length in bytes
    uint16_t sectionNum = 0;  ///< Number of sections
};

// Section header (0x08 bytes), the magic is lyt1, pan1, pic1 or another kind.
struct RlytBlock {
    uint32_t kind = 0;         ///< Section magic
    uint32_t size = 0;         ///< Section length in bytes
    std::vector<uint8_t> data; ///< Raw section payload excluding the header
};

class RlytFile : public esfa::interface::ParsedAsset {
public:
    RlytFileHeader header;              ///< NW4R layout header
    std::vector<RlytBlock> blocks;      ///< lyt1 / pan1 / pic1 layout blocks
    std::string sourceFile;  // For debugging
};

void RegisterRlyt(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
