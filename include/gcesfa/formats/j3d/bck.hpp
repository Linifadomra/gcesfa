#pragma once

/**
 * @file bck.hpp
 *
 * Data model and reader/writer for Nintendo J3D BCK joint transformation animation format.
 *
 * References:
 *  - https://github.com/LordNed/J3D-Model-Viewer
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTransformKeyData)
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// J3D Animation File Header (0x20 bytes).
struct BckFileHeader {
    uint32_t magic1 = 0;                    ///< Magic identifier 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    ///< Sub-type identifier 'bck1' (0x62636B31) or 'bck0'
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockNum = 0;                  ///< Number of sections/blocks in file (typically 1: 'ANK1')
    std::array<uint8_t, 16> svnRevision{};  ///< SVR revision / alignment padding (16 bytes)
};

// J3D Animation Section Block (0x08 bytes).
struct BckBlock {
    uint32_t tag = 0;                       ///< FourCC section tag (such as 'ANK1')
    uint32_t size = 0;                      ///< Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              ///< Raw block payload excluding 8-byte header
};

struct BckKeyTable {
    uint16_t maxFrame = 0;
    uint16_t offset = 0;
    uint16_t type = 0;
};

struct BckJointAnimation {
    std::array<BckKeyTable, 3> scale;       ///< X, Y, Z scale track keys
    std::array<BckKeyTable, 3> rotation;    ///< X, Y, Z rotation track keys
    std::array<BckKeyTable, 3> translation; ///< X, Y, Z translation track keys
};

struct BckAnimation {
    uint8_t attribute = 0;
    uint8_t decShift = 0;
    int16_t frameMax = 0;
    uint16_t jointNum = 0;

    std::vector<BckJointAnimation> joints;
    std::vector<float> scaleValues;
    std::vector<int16_t> rotationValues;
    std::vector<float> translationValues;

    float sampleScale(uint32_t joint, uint32_t axis, float frame) const;
    float sampleRotation(uint32_t joint, uint32_t axis, float frame) const;
    float sampleTranslation(uint32_t joint, uint32_t axis, float frame) const;
};

// Top-Level Asset Representation for .bck files.
class BckFile : public esfa::interface::ParsedAsset {
public:
    BckFileHeader header;                   ///< File header (0x20 bytes)
    std::vector<BckBlock> blocks;           ///< Animation data blocks
    std::vector<uint8_t> seAnmData;         ///< Sound effect animation data (SE)
    BckAnimation animation;                 ///< Deserialized joint animation curves
};

void RegisterBck(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
