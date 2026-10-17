#pragma once

/**
 * @file bls.hpp
 *
 * Data model and reader/writer for Nintendo J3D BLS cluster deformation format.
 *
 * References:
 *  - https://mkdd.org/wiki/BLS_(File_Format)
 *  - JSystem J3DGraphLoader (J3DClusterLoader.h, J3DSkinDeform.h)
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// J3D Animation File Header (0x20 bytes).
struct BlsFileHeader {
    uint32_t magic1 = 0;                    ///< Magic identifier 'J3D1' (0x4A334431)
    uint32_t magic2 = 0;                    ///< Sub-type identifier 'bls1' (0x626C7331), 'bls0', or 'bls2'
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockNum = 0;                  ///< Number of sections/blocks in file (typically 1: 'CLS1')
    std::array<uint8_t, 16> svnRevision{};  ///< SVR revision / alignment padding (16 bytes)
};

// J3D Animation Section Block (0x08 bytes header + payload).
struct BlsBlock {
    uint32_t tag = 0;                       ///< FourCC section tag ('CLS1')
    uint32_t size = 0;                      ///< Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              ///< Raw payload excluding 8-byte header
};

// Cluster Shape Deformation Definition Block (0x40 bytes header).
struct BlsCls1Block {
    uint32_t tag = 0x434C5331;              ///< File Magic ('CLS1')
    uint32_t size = 0;                      ///< Block size (usually 0xCDCDCDCD)
    uint16_t clusterNum = 0;                ///< Cluster Count (usually 1)
    uint16_t clusterKeyNum = 0;             ///< Cluster Key Count
    uint16_t normalBlendCount = 0;          ///< Normal Blend Count
    uint16_t vtxPosNum = 0;                 ///< Vertex Position Count
    uint16_t vtxNrmNum = 0;                 ///< Vertex Normal Count
    uint16_t padding = 0;                   ///< 2-byte Padding
    uint32_t clusterOff = 0;                ///< Cluster Table Offset
    uint32_t clusterKeyOff = 0;             ///< Cluster Key Table Offset
    uint32_t normalBlendOff = 0;            ///< Normal Blend Table Offset
    uint32_t vtxPosOff = 0;                 ///< Vertex Position Table Offset
    uint32_t vtxNrmOff = 0;                 ///< Vertex Normal Table Offset
    uint32_t clusterNameOff = 0;            ///< Cluster Stringtable Offset
    uint32_t clusterKeyNameOff = 0;         ///< Cluster Key Stringtable Offset
    uint8_t padding2[16]{};                 ///< 16-byte Padding
};

// Cluster (0x24 bytes).
struct BlsCluster {
    float maxBlendAngle = 0.0f;             ///< Maximum Blend Angle
    float minBlendAngle = 0.0f;             ///< Minimum Blend Angle
    uint32_t clusterKeyAddress = 0;         ///< Cluster Key Address
    uint8_t flag = 0;                       ///< Flag
    uint8_t padding[3]{};                   ///< 3-byte Padding
    uint16_t clusterKeyCount = 0;           ///< Cluster Key Count
    uint16_t vtxPosCount = 0;               ///< Vertex Position Count
    uint16_t vtxNrmCount = 0;               ///< Vertex Normal Count
    uint16_t normalBlendCount = 0;          ///< Normal Blend Count
    uint32_t vtxPosIndexOff = 0;            ///< Vertex Position Index Offset
    uint32_t normalBlendOff = 0;            ///< Normal Blend Offset
    uint32_t deformerOff = 0;               ///< Deformer Offset (usually 0x0000)
};

// Cluster Key (0x0C bytes).
struct BlsClusterKey {
    uint16_t vtxPosCount = 0;               ///< Vertex Position Count
    uint16_t vtxNrmCount = 0;               ///< Vertex Normal Count
    uint32_t vtxPosIndexOff = 0;            ///< Vertex Position Index Offset
    uint32_t vtxNrmIndexOff = 0;            ///< Vertex Normal Index Offset
};

// Normal Blend (0x0C bytes).
struct BlsNormalBlend {
    uint16_t vtxNrmCount = 0;               ///< Vertex Normal Count
    uint16_t padding = 0;                   ///< 2-byte Padding
    uint32_t srcVtxNrmIndexOff = 0;         ///< Start Vertex Normal Index Offset
    uint32_t dstVtxNrmIndexOff = 0;         ///< Destination Vertex Normal Index Offset
};

// Vertex Position (0x0C bytes).
struct BlsVertexPosition {
    float x = 0.0f;                         ///< X-Coordinate
    float y = 0.0f;                         ///< Y-Coordinate
    float z = 0.0f;                         ///< Z-Coordinate
};

// Vertex Index (Cluster Key) (0x02 bytes: sign bits + 13-bit index).
struct BlsVertexIndex {
    uint16_t raw = 0;                       ///< Raw 16-bit packed index

    bool SignX() const { return (raw & 0x8000) != 0; }
    bool SignY() const { return (raw & 0x4000) != 0; }
    bool SignZ() const { return (raw & 0x2000) != 0; }
    uint16_t Index() const { return raw & 0x1FFF; }
};

// Top-Level Asset Representation for .bls files.
class BlsFile : public esfa::interface::ParsedAsset {
public:
    BlsFileHeader header;                        ///< File header
    BlsCls1Block cls1;                           ///< CLS1 block header
    std::vector<BlsCluster> clusters;            ///< Cluster entries
    std::vector<BlsClusterKey> clusterKeys;      ///< Cluster key entries
    std::vector<BlsNormalBlend> normalBlends;    ///< Normal blend entries
    std::vector<BlsVertexPosition> vtxPositions; ///< Vertex position coordinates
    std::vector<BlsVertexPosition> vtxNormals;   ///< Vertex normal vectors
    std::vector<BlsBlock> blocks;                ///< Raw section blocks
};

void RegisterBls(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
