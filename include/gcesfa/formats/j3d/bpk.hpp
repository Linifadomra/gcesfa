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
#include "gcesfa/formats/j3d/j3d.hpp"

namespace gcesfa::formats {

// J3D Animation File Header (0x20 bytes).
struct BpkFileHeader {
    uint32_t magic1 = 0;                    ///< Magic identifier 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    ///< Sub-type identifier 'bpk1' (0x62706B31) or 'bpk0'
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockNum = 0;                  ///< Number of sections/blocks in file (typically 1: 'PAK1')
    std::array<uint8_t, 16> svnRevision{};  ///< SVR revision / alignment padding (16 bytes)
};

// J3D Animation Section Block (0x08 bytes header + payload).
struct BpkBlock {
    uint32_t tag = 0;                       ///< FourCC section tag ('PAK1')
    uint32_t size = 0;                      ///< Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              ///< Raw payload excluding 8-byte header
};

// Animation Track Keyframe Entry (0x06 bytes).
struct BpkKeyframe {
    uint16_t time = 0;                      ///< Keyframe time in frames
    int16_t value = 0;                      ///< Color value
    int16_t tangent = 0;                    ///< Tangent slope
};

// Component Track Descriptor (0x06 bytes).
struct BpkComponentTrack {
    uint16_t keyNum = 0;                    ///< Keyframe count
    uint16_t firstKey = 0;                  ///< Starting index
    uint16_t tangent = 0;                   ///< Tangent type (0: linear, 1: hermite)
};

// Material Color Animation Entry (0x18 bytes).
struct BpkColorAnimationEntry {
    BpkComponentTrack red;                  ///< Red component entry
    BpkComponentTrack green;                ///< Green component entry
    BpkComponentTrack blue;                 ///< Blue component entry
    BpkComponentTrack alpha;                ///< Alpha component entry
};

// Material Color Keyframe Animation Block (0x34 bytes header).
struct BpkPak1Block {
    uint32_t tag = 0x50414B31;              ///< Magic 'PAK1'
    uint32_t size = 0;                      ///< Section size
    uint8_t loopMode = 0;                   ///< Loop mode
    uint8_t padding = 0;                    ///< Padding bytes
    uint16_t duration = 0;                  ///< Duration
    uint16_t updateMatNum = 0;              ///< Color Animation count
    uint16_t rCount = 0;                    ///< Red key count
    uint16_t gCount = 0;                    ///< Green key count
    uint16_t bCount = 0;                    ///< Blue key count
    uint16_t aCount = 0;                    ///< Alpha key count
    uint32_t tableOff = 0;                  ///< Offset to track descriptors
    uint32_t matIdOff = 0;                  ///< Offset to material ID index remap table
    uint32_t nameTabOff = 0;                ///< Offset to material name table
    uint32_t rValOff = 0;                   ///< Offset to red values
    uint32_t gValOff = 0;                   ///< Offset to green values
    uint32_t bValOff = 0;                   ///< Offset to blue values
    uint32_t aValOff = 0;                   ///< Offset to alpha values
};

// Top-Level Asset Representation for .bpk files.
class BpkFile : public esfa::interface::ParsedAsset {
public:
    BpkFileHeader header;                   ///< File header
    BpkPak1Block pak1;                      ///< PAK1 block header
    std::vector<BpkColorAnimationEntry> animations; ///< Color animation entries
    std::vector<int16_t> rValues;           ///< Red key values
    std::vector<int16_t> gValues;           ///< Green key values
    std::vector<int16_t> bValues;           ///< Blue key values
    std::vector<int16_t> aValues;           ///< Alpha key values
    std::vector<uint16_t> materialIds;      ///< Remapped material IDs
    std::vector<BpkBlock> blocks;           ///< Raw section blocks
};

void RegisterBpk(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
