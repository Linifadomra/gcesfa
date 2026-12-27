#pragma once

/**
 * @file blk.hpp
 *
 * Data model and reader/writer for Nintendo J3D BLK cluster animation format.
 *
 * References:
 *  - https://mkdd.org/wiki/BLK_(File_Format)
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmClusterKey)
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// J3D Animation File Header (0x20 bytes).
struct BlkFileHeader {
    uint32_t magic1 = 0;                    ///< Magic identifier 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    ///< Sub-type identifier 'blk1' (0x626C6B31) or 'blk0'
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockNum = 0;                  ///< Number of sections/blocks in file (typically 1: 'CLK1')
    std::array<uint8_t, 16> svnRevision{};  ///< SVR revision / alignment padding (16 bytes)
};

// J3D Animation Section Block (0x08 bytes header + payload).
struct BlkBlock {
    uint32_t tag = 0;                       ///< FourCC section tag ('CLK1')
    uint32_t size = 0;                      ///< Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              ///< Raw payload excluding 8-byte header
};

// Morph Cluster Keyframe Animation Block (0x18 bytes header).
struct BlkClk1Block {
    uint32_t tag = 0x434C4B31;              ///< Magic 'CLK1'
    uint32_t size = 0;                      ///< Section size
    uint8_t loopMode = 0;                   ///< Loop mode
    uint8_t padding = 0;                    ///< Angle scale (unused)
    uint16_t duration = 0;                  ///< Duration (in frames)
    uint16_t clusterNum = 0;                ///< Cluster count
    uint16_t weightNum = 0;                 ///< Scale count
    uint32_t tableOff = 0;                  ///< Cluster offset
    uint32_t weightOff = 0;                 ///< Scale offset
};

// Cluster Entry (0x06 bytes).
struct BlkClusterEntry {
    uint16_t duration = 0;                  ///< Duration
    uint16_t offset = 0;                    ///< Offset
    uint16_t tangentType = 0;               ///< Tangent Type
};

// Scale Entry (0x08 or 0x0C bytes depending on tangent type).
struct BlkScaleEntry {
    uint16_t frame = 0;                     ///< Frame
    uint16_t value = 0;                     ///< Value
    float tangentIn = 0.0f;                 ///< Tangent in
    float tangentOut = 0.0f;                ///< Tangent out (if Tantype = 1)
};

// Top-Level Asset Representation for .blk files.
class BlkFile : public esfa::interface::ParsedAsset {
public:
    BlkFileHeader header;                   ///< File header
    BlkClk1Block clk1;                      ///< CLK1 block header
    std::vector<BlkClusterEntry> clusters;  ///< Cluster entries
    std::vector<BlkScaleEntry> scales;      ///< Scale entries
    std::vector<BlkBlock> blocks;           ///< Raw section blocks
};

void RegisterBlk(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
