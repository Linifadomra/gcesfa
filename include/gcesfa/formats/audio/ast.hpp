#pragma once

/**
 * @file ast.hpp
 *
 * Reader for the Nintendo STRM / ADP (.ast) audio stream format.
 *
 */

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// Top-Level Asset Representation for .ast files.
class AstFile : public esfa::interface::ParsedAsset {
public:
    uint16_t format = 0;
    uint16_t channels = 0;
    uint16_t loopFlag = 0;
    uint32_t sampleRate = 32000;
    uint32_t totalSamples = 0;
    uint32_t loopStart = 0;
    uint32_t loopEnd = 0;
    uint32_t blockSize = 0;
    size_t blockCount = 0;
    struct Block {
        std::array<int16_t, 12> history{};
        std::vector<uint8_t> data;
    };
    std::vector<Block> blocks;
    std::vector<uint8_t> data;
};

void RegisterAst(esfa::interface::Registry& registry);

} // namespace gcesfa::formats

