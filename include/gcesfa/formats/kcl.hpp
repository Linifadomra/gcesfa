#pragma once

/**
 * @file kcl.hpp
 *
 * Data model and reader/writer for Nintendo KCL 3D spatial collision mesh format.
 *
 * References:
 *  - Nintendo standard KCL collision specification
 */

#include <cstdint>
#include <memory>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

struct KclVec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct KclHeader {
    uint32_t posDataOffset = 0;             // Offset to position array
    uint32_t nrmDataOffset = 0;             // Offset to normal array
    uint32_t prismDataOffset = 0;           // Offset to prism array
    uint32_t blockDataOffset = 0;           // Offset to spatial block array
    float prismThickness = 0.0f;
    KclVec3 minPos = {0.0f, 0.0f, 0.0f};
    uint32_t maskX = 0;
    uint32_t maskY = 0;
    uint32_t maskZ = 0;
    uint32_t shiftWidth = 0;
    uint32_t shiftX = 0;
    uint32_t shiftXY = 0;
    uint32_t padding[2] = {0, 0};           // 8 bytes padding to 64-byte header
};

struct KclPrism {
    float length = 0.0f;
    uint16_t posIndex = 0;
    uint16_t dirIndex = 0;
    uint16_t normalAIndex = 0;
    uint16_t normalBIndex = 0;
    uint16_t normalCIndex = 0;
    uint16_t attribute = 0;                 // Collision surface type flag
};

class KclFile : public esfa::interface::ParsedAsset {
public:
    KclHeader header;
    std::vector<KclVec3> positions;
    std::vector<KclVec3> normals;
    std::vector<KclPrism> prisms;
    std::vector<uint8_t> spatialBlocks;
};

void RegisterKcl(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
