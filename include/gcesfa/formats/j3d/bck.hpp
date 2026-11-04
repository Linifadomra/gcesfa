#pragma once

/**
 * @file bck.hpp
 *
 * Data model and reader/writer for Nintendo J3D BCK joint transformation animation format.
 *
 * References:
 *  - https://github.com/LordNed/J3D-Model-Viewer
 *  - https://wiki.cloudmodding.com/zgcn/BCK
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTransformKeyData)
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "gcesfa/formats/j3d/j3d.hpp"

namespace gcesfa::formats {

// J3D Animation File Header (0x20 bytes).
struct BckFileHeader {
    uint32_t magic1 = 0;                    ///< Magic identifier 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    ///< Sub-type identifier 'bck1' (0x62636B31) or 'bck0'
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockNum = 0;                  ///< Number of sections/blocks in file (typically 1: 'ANK1')
    std::array<uint8_t, 16> svnRevision{};  ///< SVR revision / alignment padding (16 bytes)
};

// J3D Animation Section Block (0x08 bytes header + payload).
struct BckBlock {
    uint32_t tag = 0;                       ///< FourCC section tag (such as 'ANK1')
    uint32_t size = 0;                      ///< Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              ///< Raw payload excluding 8-byte header
};

// Mode of storing animation curve tangents.
using BckTangentMode = J3dTangentMode;

// Animation Track Descriptor (0x06 bytes).
struct BckTrack {
    uint16_t count = 0;                                     ///< Number of keyframes in the track
    uint16_t index = 0;                                     ///< Index of the first piece of keyframe data
    BckTangentMode tangentMode = BckTangentMode::Symmetric; ///< Mode of storing animation curve tangents
};

// Joint Transformation Animation Entry (0x36 bytes).
using BckJointEntry = J3dJointEntryBase<BckTrack>;

// Joint Transformation Keyframe Block (0x24 bytes header).
struct BckAnk1Block {
    uint32_t tag = 0x414E4B31;              ///< Magic 'ANK1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint8_t loopMode = 0;                   ///< Loop mode
    uint8_t rotFrac = 0;                    ///< Multiplier for fixed-point decimal
    uint16_t duration = 0;                  ///< Number of frames in the animation
    uint16_t jointNum = 0;                  ///< The total number of keyframes, times 3
    uint16_t scaleCount = 0;                ///< Scale table count
    uint16_t rotCount = 0;                  ///< Rotation table count
    uint16_t transCount = 0;                ///< Translation table count
    uint32_t jointTableOff = 0;             ///< Offset to animation data table
    uint32_t scaleValOff = 0;               ///< Offset to scale table
    uint32_t rotValOff = 0;                 ///< Offset to rotation table
    uint32_t transValOff = 0;               ///< Offset to translation table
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
    BckFileHeader header;                   ///< File header
    BckAnk1Block ank1;                      ///< ANK1 block header
    std::vector<BckJointEntry> joints;      ///< Joint animation entries
    std::vector<float> scaleValues;         ///< Scale table values
    std::vector<int16_t> rotValues;         ///< Rotation table values
    std::vector<float> transValues;         ///< Translation table values
    std::vector<BckBlock> blocks;           ///< Raw section blocks
    std::vector<uint8_t> seAnmData;         ///< Sound animation data (SE)
    BckAnimation animation;                 ///< Deserialized joint animation curves
};

void RegisterBck(esfa::interface::Registry& registry);

} // namespace gcesfa::formats

