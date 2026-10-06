#pragma once

/**
 * @file rlan.hpp
 *
 * Data model and reader/writer for the NW4R RLAN (Revolution Layout
 * AnimatioN) format.
 *
 * References:
 *  - https://mkwiiki.org/wiki/BRLAN_(File_Format)
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// File header (0x10 bytes).
struct RlanFileHeader {
    uint32_t signature = 0;   ///< File magic, 'RLAN'
    uint16_t byteOrder = 0;   ///< Byte order mark, 0xFEFF in big-endian files
    uint16_t version = 0;     ///< Format version
    uint32_t fileSize = 0;    ///< File length in bytes
    uint16_t headerSize = 0;  ///< Header length in bytes
    uint16_t sectionNum = 0;  ///< Number of sections
};

// Section header (0x08 bytes), the magic is pat1, pai1 or another block kind.
struct RlanBlock {
    uint32_t kind = 0;         ///< Section magic
    uint32_t size = 0;         ///< Section length in bytes
    std::vector<uint8_t> data; ///< Raw section payload excluding the header
};

class RlanFile : public esfa::interface::ParsedAsset {
public:
    RlanFileHeader header;              ///< NW4R layout animation header
    std::vector<RlanBlock> blocks;      ///< pat1 / pai1 animation blocks
};

void RegisterRlan(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
