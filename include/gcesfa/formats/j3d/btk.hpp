#pragma once

/**
 * @file btk.hpp
 *
 * Data model and reader/writer for Nintendo J3D BTK texture SRT animation format.
 *
 * References:
 *  - https://pikmintkb.com/wiki/BTK_file
 *  - https://github.com/LordNed/J3D-Model-Viewer
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTextureSRTKeyData)
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "gcesfa/formats/j3d/j3d.hpp"

namespace gcesfa::formats {

// J3D Animation File Header (0x20 bytes).
struct BtkFileHeader {
    uint32_t magic1 = 0;                    ///< Magic identifier 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    ///< Sub-type identifier 'btk1' (0x62746B31) or 'btk0'
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockNum = 0;                  ///< Number of sections/blocks in file (typically 1: 'TTK1')
    std::array<uint8_t, 16> svnRevision{};  ///< SVR revision / alignment padding (16 bytes)
};

// J3D Animation Section Block (0x08 bytes header + payload).
struct BtkBlock {
    uint32_t tag = 0;                       ///< FourCC section tag (such as 'TTK1')
    uint32_t size = 0;                      ///< Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              ///< Raw payload excluding 8-byte header
};

// Matrix Mode for SRT Texture Matrix calculation.
enum class BtkMatrixMode : uint32_t {
    BasicMode = 0x00000000,                ///< Basic Mode (uses Center S/T, Scale S/T, Rot Q, Trans S/T)
    MayaMode  = 0x00000001                 ///< Maya Mode (uses Scale S/T, Rot Q, Trans S/T)
};

// Center Coordinate Entry (0x0C bytes).
struct BtkCenterCoordinate {
    float s = 0.0f;                         ///< Center S
    float t = 0.0f;                         ///< Center T
    float q = 0.0f;                         ///< Center Q
};

// Texture Animation Track Descriptor (0x06 bytes).
using BtkTrack = J3dKeyTrack;

// Texture Coordinate SRT Animation Entry (0x12 bytes: 3 tracks for S, T, Q).
struct BtkTextureAnimationEntry {
    BtkTrack s;                             ///< S coordinate track
    BtkTrack t;                             ///< T coordinate track
    BtkTrack q;                             ///< Q coordinate track
};

// Texture Coordinate SRT Animation Block (0x5C bytes header).
struct BtkTtk1Block {
    uint32_t tag = 0x54544B31;              ///< Magic 'TTK1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint8_t loopMode = 0;                   ///< Loop Mode
    uint8_t rotFrac = 0;                    ///< Rotation Frac (multiplier for fixed-point decimal)
    uint16_t duration = 0;                  ///< Duration (number of frames in the animation)
    uint16_t updateMatNum = 0;              ///< Keyframe Count (total number of keyframes, times 3)
    uint16_t scaleCount = 0;                ///< Scale Table Count
    uint16_t rotCount = 0;                  ///< Rotation Table Count
    uint16_t transCount = 0;                ///< Translation Table Count
    uint32_t tableOff = 0;                  ///< Animation Data Table Offset
    uint32_t matIdOff = 0;                  ///< Remap Table Offset (not used at runtime)
    uint32_t nameTab1Off = 0;               ///< Name Table Offset (material names to bind against)
    uint32_t texMtxIdOff = 0;               ///< Texture Coordinate Index Table Offset
    uint32_t centerOff = 0;                 ///< Center Coordinate Table Offset
    uint32_t scaleValOff = 0;               ///< Scale Table Offset
    uint32_t rotValOff = 0;                 ///< Rotation Table Offset
    uint32_t transValOff = 0;               ///< Translation Table Offset
    uint16_t matNum2 = 0;                   ///< Post-matrix animated material count
    uint16_t scaleCount2 = 0;               ///< Post-matrix scale table count
    uint16_t rotCount2 = 0;                 ///< Post-matrix rotation table count
    uint16_t transCount2 = 0;               ///< Post-matrix translation table count
    uint32_t table2Off = 0;                 ///< Post-matrix animation data table offset
    uint32_t matId2Off = 0;                 ///< Post-matrix remap table offset
    uint32_t nameTab2Off = 0;               ///< Post-matrix name table offset
    uint32_t texMtxId2Off = 0;              ///< Post-matrix texture coordinate index table offset
    uint32_t center2Off = 0;                ///< Post-matrix center coordinate table offset
    uint32_t scaleVal2Off = 0;              ///< Post-matrix scale table offset
    uint32_t rotVal2Off = 0;                ///< Post-matrix rotation table offset
    uint32_t transVal2Off = 0;              ///< Post-matrix translation table offset
    BtkMatrixMode texMtxCalcType = BtkMatrixMode::BasicMode; ///< Matrix Mode (0: Basic Mode, 1: Maya Mode)
};

// Top-Level Asset Representation for .btk files.
class BtkFile : public esfa::interface::ParsedAsset {
public:
    BtkFileHeader header;                             ///< File header
    BtkTtk1Block ttk1;                                ///< TTK1 block header
    std::vector<BtkTextureAnimationEntry> animations; ///< Texture SRT animation entries
    std::vector<BtkCenterCoordinate> centers;         ///< Material center coordinates
    std::vector<float> scaleValues;                   ///< Scale table values
    std::vector<int16_t> rotValues;                   ///< Rotation table values
    std::vector<float> transValues;                   ///< Translation table values
    std::vector<BtkBlock> blocks;                     ///< Raw section blocks
};

void RegisterBtk(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
