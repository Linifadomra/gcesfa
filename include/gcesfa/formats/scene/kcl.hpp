#pragma once

/**
 * @file kcl.hpp
 *
 * Data model and reader/writer for Nintendo KCL 3D spatial collision mesh format.
 *
 * References:
 *  - Nintendo standard KCL collision specification
 */

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// 3D Vector with Single-Precision Floats (0x0C bytes).
struct KclVec3 {
    float x = 0.0f;                         ///< X coordinate
    float y = 0.0f;                         ///< Y coordinate
    float z = 0.0f;                         ///< Z coordinate
};

// Spatial Collision Mesh Header (0x40 bytes).
struct KclHeader {
    uint32_t posDataOffset = 0;             ///< Offset to vertex position array relative to file start
    uint32_t nrmDataOffset = 0;             ///< Offset to normal vector array relative to file start
    uint32_t prismDataOffset = 0;           ///< Offset to collision prism array relative to file start
    uint32_t blockDataOffset = 0;           ///< Offset to spatial partitioning octree block array relative to file start
    float prismThickness = 0.0f;            ///< Collision prism thickness margin
    KclVec3 minPos = {0.0f, 0.0f, 0.0f};    ///< Minimum coordinate bounding corner (0x0C bytes)
    uint32_t maskX = 0;                     ///< Octree coordinate mask for X axis
    uint32_t maskY = 0;                     ///< Octree coordinate mask for Y axis
    uint32_t maskZ = 0;                     ///< Octree coordinate mask for Z axis
    uint32_t shiftWidth = 0;                ///< Octree spatial block shift width
    uint32_t shiftX = 0;                    ///< Octree coordinate shift factor for X
    uint32_t shiftXY = 0;                   ///< Octree coordinate shift factor for XY
    uint32_t padding[2] = {0, 0};           ///< Header padding to 0x40 bytes
};

// Spatial Collision Prism (0x10 bytes).
struct KclPrism {
    float length = 0.0f;                    ///< Prism length along face normal
    uint16_t posIndex = 0;                  ///< Index into vertex position array
    uint16_t dirIndex = 0;                  ///< Index into face direction normal array
    uint16_t normalAIndex = 0;              ///< Index into edge A boundary normal array
    uint16_t normalBIndex = 0;              ///< Index into edge B boundary normal array
    uint16_t normalCIndex = 0;              ///< Index into edge C boundary normal array
    uint16_t attribute = 0;                 ///< Collision surface type and interaction flags
};

// Top-Level Asset Representation for .kcl files.
class KclFile : public esfa::interface::ParsedAsset {
public:
    KclHeader header;                       ///< Collision header (0x40 bytes)
    std::vector<KclVec3> positions;         ///< Vertex positions
    std::vector<KclVec3> normals;           ///< Normal vectors
    std::vector<KclPrism> prisms;           ///< Collision prisms
    std::vector<uint8_t> spatialBlocks;     ///< Spatial partitioning octree and leaf lists
};

void RegisterKcl(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
