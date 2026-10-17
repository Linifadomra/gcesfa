#pragma once

/**
 * @file btp.hpp
 *
 * Data model and reader/writer for Nintendo J3D BTP texture pattern animation format.
 *
 * References:
 *  - https://wiki.cloudmodding.com/zgcn/BTP
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTexPattern)
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// J3D Animation File Header (0x20 bytes).
struct BtpFileHeader {
    uint32_t magic1 = 0;                    ///< Magic identifier 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    ///< Sub-type identifier 'btp1' (0x62747031) or 'btp0'
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockNum = 0;                  ///< Number of sections/blocks in file (typically 1: 'TPT1')
    std::array<uint8_t, 16> svnRevision{};  ///< SVR revision / alignment padding (16 bytes)
};

// J3D Animation Section Block (0x08 bytes header + payload).
struct BtpBlock {
    uint32_t tag = 0;                       ///< FourCC section tag ('TPT1')
    uint32_t size = 0;                      ///< Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              ///< Raw payload excluding 8-byte header
};

// Texture Pattern Keyframe Entry (0x08 bytes).
struct BtpKeyframeEntry {
    uint16_t frameCount = 0;                ///< Number of frames in the animation
    uint16_t firstIndexOffset = 0;          ///< Index of the first texture index in the texture index bank
    uint16_t unknown1 = 0;                  ///< Unknown 1 (always 0x00FF?)
    uint16_t unknown2 = 0;                  ///< Unknown 2 (always 0xFFFF?)
};

// Texture Pattern Keyframe Block (0x20 bytes header).
struct BtpTpt1Block {
    uint32_t tag = 0x54505431;              ///< Magic 'TPT1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint8_t loopMode = 0;                   ///< Loop mode / flag
    uint8_t padding = 0;                    ///< Angle multiplier (unused)
    uint16_t duration = 0;                  ///< Animation length in frames
    uint16_t updateMatNum = 0;              ///< Keyframe count / number of animated materials
    uint16_t valNum = 0;                    ///< Number of texture indices in bank
    uint32_t tableOff = 0;                  ///< Keyframe data offset (updateMatNum * 0x08 bytes)
    uint32_t valOff = 0;                    ///< Texture index bank offset
    uint32_t matIdOff = 0;                  ///< Remap table offset / material ID table
    uint32_t nameTabOff = 0;                ///< String table offset / material name table
};

// Top-Level Asset Representation for .btp files.
class BtpFile : public esfa::interface::ParsedAsset {
public:
    BtpFileHeader header;                    ///< File header
    BtpTpt1Block tpt1;                       ///< TPT1 block header
    std::vector<BtpKeyframeEntry> keyframes; ///< Keyframe entries
    std::vector<uint16_t> textureIndices;    ///< Texture index bank values
    std::vector<uint16_t> materialIds;       ///< Material ID remap table
    std::vector<BtpBlock> blocks;            ///< Raw section blocks
};

void RegisterBtp(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
