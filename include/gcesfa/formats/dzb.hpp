#pragma once

/**
 * @file dzb.hpp
 *
 * Data model and reader/writer for Nintendo DZB 3D octree collision mesh format.
 *
 * References:
 *  - https://wiki.cloudmodding.com/tww/DZB
 *  - JSystem / Twilight Princess collision engine (d_bg_w.h, cBgD_t)
 */

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

struct DzbVec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct DzbSVec3 {
    int16_t x = 0;
    int16_t y = 0;
    int16_t z = 0;
};

struct DzbHeader {
    uint32_t vtxCount = 0;                  // Number of vertices
    uint32_t vtxOffset = 0;                 // Offset to vertex table
    uint32_t triCount = 0;                  // Number of triangles
    uint32_t triOffset = 0;                 // Offset to triangle table
    uint32_t blkCount = 0;                  // Number of spatial block entries
    uint32_t blkOffset = 0;                 // Offset to block table
    uint32_t treeCount = 0;                 // Number of octree node entries
    uint32_t treeOffset = 0;                // Offset to octree node table
    uint32_t grpCount = 0;                  // Number of group entries
    uint32_t grpOffset = 0;                 // Offset to group table
    uint32_t propCount = 0;                 // Number of surface property entries
    uint32_t propOffset = 0;                // Offset to property table
    uint32_t padding = 0;                   // Always 0
};

struct DzbTriangle {
    uint16_t vtx0 = 0;
    uint16_t vtx1 = 0;
    uint16_t vtx2 = 0;
    uint16_t propId = 0;                    // Index into property table
    uint16_t grpId = 0;                     // Index into group table
};

struct DzbBlock {
    uint16_t startTriIndex = 0;             // Start index in triangle table
};

struct DzbTreeNode {
    uint16_t flag = 0;                      // 1 = leaf node
    uint16_t parentId = 0;
    uint16_t id[8] = {0};                   // Child node or block indices
};

struct DzbGroup {
    uint32_t nameOffset = 0;
    std::string name;
    DzbVec3 scale = {1.0f, 1.0f, 1.0f};
    DzbSVec3 rotation = {0, 0, 0};
    uint16_t pad = 0;                       // 2 bytes alignment padding before translation
    DzbVec3 translation = {0.0f, 0.0f, 0.0f};
    uint16_t parent = 0xFFFF;
    uint16_t nextSibling = 0xFFFF;
    uint16_t firstChild = 0xFFFF;
    uint16_t roomId = 0;
    uint16_t firstVtxIdx = 0;
    uint16_t treeIdx = 0;
    uint32_t info = 0;
};

struct DzbProperty {
    uint32_t info0 = 0;
    uint32_t info1 = 0;
    uint32_t info2 = 0;
    uint32_t passFlag = 0;
};

class DzbFile : public esfa::interface::ParsedAsset {
public:
    DzbHeader header;
    std::vector<DzbVec3> vertices;
    std::vector<DzbTriangle> triangles;
    std::vector<DzbBlock> blocks;
    std::vector<DzbTreeNode> treeNodes;
    std::vector<DzbGroup> groups;
    std::vector<DzbProperty> properties;
    std::vector<uint8_t> stringPool;
};

void RegisterDzb(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
