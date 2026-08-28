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

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// 3D Vector with Single-Precision Floats (0x0C bytes).
struct DzbVec3 {
    float x = 0.0f;                         ///< X coordinate
    float y = 0.0f;                         ///< Y coordinate
    float z = 0.0f;                         ///< Z coordinate
};

// 3D Vector with Signed 16-Bit Integers (0x06 bytes).
struct DzbSVec3 {
    int16_t x = 0;                          ///< X angle or coordinate component
    int16_t y = 0;                          ///< Y angle or coordinate component
    int16_t z = 0;                          ///< Z angle or coordinate component
};

// Collision Mesh Header (0x34 bytes).
struct DzbHeader {
    uint32_t vtxCount = 0;                  ///< Number of vertices in vertex table
    uint32_t vtxOffset = 0;                 ///< Byte offset to vertex array
    uint32_t triCount = 0;                  ///< Number of triangles in face table
    uint32_t triOffset = 0;                 ///< Byte offset to triangle array
    uint32_t blkCount = 0;                  ///< Number of spatial block entries
    uint32_t blkOffset = 0;                 ///< Byte offset to spatial block array
    uint32_t treeCount = 0;                 ///< Number of octree node entries
    uint32_t treeOffset = 0;                ///< Byte offset to octree node array
    uint32_t grpCount = 0;                  ///< Number of collision mesh groups
    uint32_t grpOffset = 0;                 ///< Byte offset to collision group table
    uint32_t propCount = 0;                 ///< Number of surface property entries
    uint32_t propOffset = 0;                ///< Byte offset to surface property table
    uint32_t padding = 0;                   ///< Header padding / alignment, always 0
};

// Collision Triangle Face Definition (0x0A bytes).
struct DzbTriangle {
    uint16_t vtx0 = 0;                      ///< Vertex 0 index
    uint16_t vtx1 = 0;                      ///< Vertex 1 index
    uint16_t vtx2 = 0;                      ///< Vertex 2 index
    uint16_t propId = 0;                    ///< Index into surface property table
    uint16_t grpId = 0;                     ///< Index into collision group table
};

// Spatial Block Entry (0x02 bytes).
struct DzbBlock {
    uint16_t startTriIndex = 0;             ///< Start index in triangle face table (terminated by 0xFFFF)
};

// Octree Spatial Partitioning Node (0x14 bytes).
struct DzbTreeNode {
    uint16_t flag = 0;                      ///< Node flag (1 = leaf node containing block index, 0 = branch node)
    uint16_t parentId = 0;                  ///< Index of parent octree node
    std::array<uint16_t, 8> id{};           ///< Eight child octree node or spatial block indices
};

// Collision Group Header (0x34 bytes).
struct DzbGroup {
    uint32_t nameOffset = 0;                ///< Byte offset to group name string in string pool
    std::string name;                       ///< Resolved collision group name string
    DzbVec3 scale = {1.0f, 1.0f, 1.0f};     ///< Group coordinate space 3D scale
    DzbSVec3 rotation = {0, 0, 0};          ///< Group 3D rotation angles in BAM format
    uint16_t pad = 0;                       ///< Alignment padding before translation
    DzbVec3 translation = {0.0f, 0.0f, 0.0f}; ///< Group world position translation
    uint16_t parent = 0xFFFF;               ///< Index of parent group node
    uint16_t nextSibling = 0xFFFF;          ///< Index of next sibling group node
    uint16_t firstChild = 0xFFFF;           ///< Index of first child group node
    uint16_t roomId = 0;                    ///< Room ID associated with this collision group
    uint16_t firstVtxIdx = 0;               ///< First vertex index owned by group
    uint16_t treeIdx = 0;                   ///< Octree root node index for group
    uint32_t info = 0;                      ///< Group metadata flags
};

// Collision Surface Property Definition (0x10 bytes).
struct DzbProperty {
    uint32_t info0 = 0;                     ///< Surface attribute bit flags (sound, material, effect, camera properties)
    uint32_t info1 = 0;                     ///< Secondary surface attribute flags
    uint32_t info2 = 0;                     ///< Additional surface configuration flags
    uint32_t passFlag = 0;                  ///< Entity pass-through / collision filter flags
};

// Top-Level Asset Representation for .dzb files.
class DzbFile : public esfa::interface::ParsedAsset {
public:
    DzbHeader header;                       ///< Collision file header (0x34 bytes)
    std::vector<DzbVec3> vertices;          ///< Vertex coordinate array
    std::vector<DzbTriangle> triangles;      ///< Collision triangle face array
    std::vector<DzbBlock> blocks;           ///< Spatial leaf block list
    std::vector<DzbTreeNode> treeNodes;     ///< Octree spatial hierarchy nodes
    std::vector<DzbGroup> groups;           ///< Collision object groups
    std::vector<DzbProperty> properties;    ///< Surface property attribute table
    std::vector<uint8_t> stringPool;        ///< Group name string pool
};

void RegisterDzb(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
