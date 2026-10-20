#pragma once

/**
 * @file gmx.hpp
 *
 * Parser for GMX2 3D model format
 * .gmx is a format used in Wii U games (Twilight Princess HD)
 */

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

#include <cstdint>
#include <vector>

namespace gcesfa::formats {

struct GmxVertex {
    float pos[3] = {0.0f, 0.0f, 0.0f};
    float norm[3] = {0.0f, 0.0f, 0.0f};
    uint8_t color[4] = {255, 255, 255, 255};
    float uv[2] = {0.0f, 0.0f};
};

struct GmxSubmesh {
    uint32_t stride = 36;
    uint32_t vertCount = 0;
    uint32_t indexCount = 0;
    std::vector<GmxVertex> vertices;
    std::vector<uint16_t> indices;
};

struct GmxBlock {
    uint32_t tag = 0;
    uint32_t size = 0;
    std::vector<uint8_t> data;
};

class GmxFile : public esfa::interface::ParsedAsset {
public:
    uint32_t magic = 0;
    uint32_t headerSize = 8;
    std::vector<GmxBlock> blocks;
    std::vector<GmxSubmesh> meshes;
};

void RegisterGmx(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
