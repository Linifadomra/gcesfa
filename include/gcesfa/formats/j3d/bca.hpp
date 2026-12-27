#pragma once

/**
 * @file bca.hpp
 *
 * Data model and reader/writer for Nintendo J3D BCA full joint animation format.
 *
 * References:
 *  - https://mkdd.org/wiki/BCA_(File_Format)
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTransformFull)
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "gcesfa/formats/j3d/j3d.hpp"

namespace gcesfa::formats {

// J3D Animation File Header (0x20 bytes).
struct BcaFileHeader {
    uint32_t magic1 = 0;                    ///< Magic identifier 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    ///< Sub-type identifier 'bca1' (0x62636131) or 'bca0'
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockNum = 0;                  ///< Number of sections/blocks in file (typically 1: 'ANF1')
    std::array<uint8_t, 16> svnRevision{};  ///< SVR revision / alignment padding (16 bytes)
};

// J3D Animation Section Block (0x08 bytes header + payload).
struct BcaBlock {
    uint32_t tag = 0;                       ///< FourCC section tag (such as 'ANF1')
    uint32_t size = 0;                      ///< Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              ///< Raw block payload excluding 8-byte header
};

// Animation Track Descriptor (0x04 bytes).
using BcaTrack = J3dFullTrack;

// Joint Transformation Animation Entry (0x24 bytes).
using BcaJointEntry = J3dJointEntryBase<BcaTrack>;

// Full Joint Transformation Block (0x24 bytes header).
struct BcaAnf1Block {
    uint32_t tag = 0x414E4631;              ///< Magic 'ANF1'
    uint32_t size = 0;                      ///< Section size
    uint8_t loopMode = 0;                   ///< Loop mode
    uint8_t rotFrac = 0;                    ///< Angle scale
    uint16_t duration = 0;                  ///< Duration (in frames)
    uint16_t jointNum = 0;                  ///< Joint / Bone count
    uint16_t scaleCount = 0;                ///< Scale count
    uint16_t rotCount = 0;                  ///< Rotation count
    uint16_t transCount = 0;                ///< Translation count
    uint32_t jointTableOff = 0;             ///< Joint / Bone offset
    uint32_t scaleValOff = 0;               ///< Scale offset
    uint32_t rotValOff = 0;                 ///< Rotation offset
    uint32_t transValOff = 0;               ///< Translation offset
};

// Top-Level Asset Representation for .bca files.
class BcaFile : public esfa::interface::ParsedAsset {
public:
    BcaFileHeader header;                   ///< File header
    BcaAnf1Block anf1;                      ///< ANF1 block header
    std::vector<BcaJointEntry> joints;      ///< Joint animation entries
    std::vector<float> scaleValues;         ///< Scale values
    std::vector<int16_t> rotValues;         ///< Rotation values
    std::vector<float> transValues;         ///< Translation values
    std::vector<BcaBlock> blocks;           ///< Raw section blocks
};

void RegisterBca(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
