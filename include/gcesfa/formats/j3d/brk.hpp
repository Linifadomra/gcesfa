#pragma once

/**
 * @file brk.hpp
 *
 * Data model and reader/writer for Nintendo J3D BRK TEV color register animation format.
 *
 * References:
 *  - https://wiki.cloudmodding.com/zgcn/BRK
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTevRegKey)
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "gcesfa/formats/j3d/j3d.hpp"

namespace gcesfa::formats {

// J3D Animation File Header (0x20 bytes).
struct BrkFileHeader {
    uint32_t magic1 = 0;                    ///< Magic identifier 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    ///< Sub-type identifier 'brk1' (0x62726B31) or 'brk0'
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockNum = 0;                  ///< Number of sections/blocks in file (typically 1: 'TRK1')
    std::array<uint8_t, 16> svnRevision{};  ///< SVR revision / alignment padding (16 bytes)
};

// J3D Animation Section Block (0x08 bytes header + payload).
struct BrkBlock {
    uint32_t tag = 0;                       ///< FourCC section tag (such as 'TRK1')
    uint32_t size = 0;                      ///< Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              ///< Raw payload excluding 8-byte header
};

// Loop Mode for BRK register color animation.
enum class BrkLoopMode : uint8_t {
    Once          = 0x00,                   ///< Plays once and stops on final frame
    OnceAndReset  = 0x01,                   ///< Plays once and stops on first frame
    Loop          = 0x02,                   ///< Loops indefinitely
    MirroredOnce  = 0x03,                   ///< Plays once, then in reverse, then stops on first frame
    MirroredLoop  = 0x04                    ///< Plays once, then in reverse, then repeats
};

// Tangent Mode for animation curve tangents.
using BrkTangentMode = J3dTangentMode;

// Animation Track Descriptor (0x06 bytes).
struct BrkTrack {
    uint16_t count = 0;                     ///< Number of keyframes in the track
    uint16_t index = 0;                     ///< Index of the first piece of keyframe data
    BrkTangentMode tangentMode = BrkTangentMode::Symmetric; ///< Mode of storing animation curve tangents
};

// Color Channel Animation Entry (0x18 bytes: 4 tracks for R, G, B, A).
struct BrkColorAnimationEntry {
    BrkTrack r;                             ///< Red track
    BrkTrack g;                             ///< Green track
    BrkTrack b;                             ///< Blue track
    BrkTrack a;                             ///< Alpha track
};

// TEV Color Register Animation Block (0x58 bytes header).
struct BrkTrk1Block {
    uint32_t tag = 0x54524B31;              ///< Magic 'TRK1'
    uint32_t size = 0;                      ///< Block size in bytes
    BrkLoopMode loopMode = BrkLoopMode::Once; ///< Loop playback mode
    uint8_t unknown = 0;                    ///< Unknown / unused byte
    uint16_t duration = 0;                  ///< Animation duration in frames
    uint16_t cRegMatNum = 0;                ///< Register Color Table Count (animated entries)
    uint16_t kRegMatNum = 0;                ///< Konstant Color Table Count (animated entries)
    uint16_t cCountR = 0;                   ///< Register Red Count
    uint16_t cCountG = 0;                   ///< Register Green Count
    uint16_t cCountB = 0;                   ///< Register Blue Count
    uint16_t cCountA = 0;                   ///< Register Alpha Count
    uint16_t kCountR = 0;                   ///< Konstant Red Count
    uint16_t kCountG = 0;                   ///< Konstant Green Count
    uint16_t kCountB = 0;                   ///< Konstant Blue Count
    uint16_t kCountA = 0;                   ///< Konstant Alpha Count
    uint32_t cRegTableOff = 0;              ///< Register Animation Data Table Offset
    uint32_t kRegTableOff = 0;              ///< Konstant Animation Data Table Offset
    uint32_t cRegMatIdOff = 0;              ///< Register Remap Table Offset
    uint32_t kRegMatIdOff = 0;              ///< Konstant Remap Table Offset
    uint32_t cRegNameTabOff = 0;            ///< Register Name Table Offset
    uint32_t kRegNameTabOff = 0;            ///< Konstant Name Table Offset
    uint32_t cValROff = 0;                  ///< Register Red Table Offset
    uint32_t cValGOff = 0;                  ///< Register Green Table Offset
    uint32_t cValBOff = 0;                  ///< Register Blue Table Offset
    uint32_t cValAOff = 0;                  ///< Register Alpha Table Offset
    uint32_t kValROff = 0;                  ///< Konstant Red Table Offset
    uint32_t kValGOff = 0;                  ///< Konstant Green Table Offset
    uint32_t kValBOff = 0;                  ///< Konstant Blue Table Offset
    uint32_t kValAOff = 0;                  ///< Konstant Alpha Table Offset
};

// Top-Level Asset Representation for .brk files.
class BrkFile : public esfa::interface::ParsedAsset {
public:
    BrkFileHeader header;                            ///< File header
    BrkTrk1Block trk1;                               ///< TRK1 block header
    std::vector<BrkColorAnimationEntry> cAnimations; ///< Register color animation entries
    std::vector<BrkColorAnimationEntry> kAnimations; ///< Konstant color animation entries
    std::vector<uint16_t> cRemap;                    ///< Register remap table
    std::vector<uint16_t> kRemap;                    ///< Konstant remap table
    std::vector<int16_t> cRedValues;                 ///< Register red values
    std::vector<int16_t> cGreenValues;               ///< Register green values
    std::vector<int16_t> cBlueValues;                ///< Register blue values
    std::vector<int16_t> cAlphaValues;               ///< Register alpha values
    std::vector<int16_t> kRedValues;                 ///< Konstant red values
    std::vector<int16_t> kGreenValues;               ///< Konstant green values
    std::vector<int16_t> kBlueValues;                ///< Konstant blue values
    std::vector<int16_t> kAlphaValues;               ///< Konstant alpha values
    std::vector<BrkBlock> blocks;                    ///< Raw section blocks
};

void RegisterBrk(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
