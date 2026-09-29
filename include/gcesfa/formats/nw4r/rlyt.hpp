#pragma once

/**
 * @file rlyt.hpp
 *
 * Data model and reader/writer for Nintendo NW4R RLYT layout format.
 *
 * Used by Revolution SDK for 2D UI layout files.
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

struct RlytFileHeader {
    uint32_t signature = 0;      // 'RLYT' (0x524C5954)
    uint16_t byteOrder = 0;      // 0xFEFF for big-endian
    uint16_t version = 0;        // Format version
    uint32_t fileSize = 0;       // Total file size
    uint16_t headerSize = 0;     // Header size (typically 0x14)
    uint16_t dataBlocks = 0;     // Number of data blocks
};

struct RlytBlock {
    uint32_t kind = 0;           // FourCC block kind ('lyt1', 'pan1', 'pic1', etc.)
    uint32_t size = 0;           // Block size including 8-byte header
    std::vector<uint8_t> data;   // Raw block payload excluding 8-byte header
};

class RlytFile : public esfa::interface::ParsedAsset {
public:
    RlytFileHeader header;
    std::vector<RlytBlock> blocks;
    std::string sourceFile;  // For debugging
};

void RegisterRlyt(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
