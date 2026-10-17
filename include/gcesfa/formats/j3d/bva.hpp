#pragma once

/**
 * @file bva.hpp
 *
 * Data model and reader/writer for Nintendo J3D BVA visibility animation format.
 *
 * References:
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmVisibilityFull)
 */

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// J3D Animation File Header (0x20 bytes).
struct BvaFileHeader {
    uint32_t magic1 = 0;                    ///< Magic identifier 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    ///< Sub-type identifier 'bva1' (0x62766131) or 'bva0'
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockNum = 0;                  ///< Number of sections/blocks in file (typically 1: 'VAF1')
    std::array<uint8_t, 16> svnRevision{};  ///< SVR revision / alignment padding (16 bytes)
};

// J3D Animation Section Block (0x08 bytes header + payload)
struct BvaBlock {
    uint32_t tag = 0;                       ///< FourCC section tag ('VAF1')
    uint32_t size = 0;                      ///< Block size including header (32-byte aligned)
    std::vector<uint8_t> data;              ///< Raw payload excluding 8-byte header
};

// Visibility Track Descriptor (0x04 bytes).
struct BvaTrack {
    uint16_t count = 0;                     ///< Number of visibility keys in track
    uint16_t offset = 0;                    ///< Index/offset of the first visibility key
};

// Visibility Full Animation Block (0x18 bytes header).
struct BvaVaf1Block {
    uint32_t tag = 0x56414631;              ///< Magic 'VAF1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint8_t loopMode = 0;                   ///< Loop mode
    uint8_t padding = 0;                    ///< Padding
    uint16_t duration = 0;                  ///< Animation duration in frames
    uint16_t nodeNum = 0;                   ///< Number of animated nodes
    uint16_t valNum = 0;                    ///< Visibility key count
    uint32_t tableOff = 0;                  ///< Offset to track descriptors (nodeNum * 0x04 bytes: count, offset)
    uint32_t valOff = 0;                    ///< Offset to visibility boolean state table
};

// Top-Level Asset Representation for .bva files.
class BvaFile : public esfa::interface::ParsedAsset {
public:
    BvaFileHeader header;                   ///< File header
    BvaVaf1Block vaf1;                      ///< VAF1 header
    std::vector<BvaTrack> tracks;           ///< Visibility track descriptors
    std::vector<uint8_t> visibilityStates;  ///< Visibility boolean state values
    std::vector<BvaBlock> blocks;           ///< Raw section blocks
};

void RegisterBva(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
