#pragma once

/**
 * @file bti.hpp
 *
 * Data model for the .bti file format
 *
 * References:
 *  - http://amnoid.de/gc/bti.txt
 *  - https://www.lumasworkshop.com/wiki/BTI_(File_Format)
 */

#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

class BtiImage : public esfa::interface::ParsedAsset
{
public:
    uint8_t imageFormat = 0;
    uint8_t alphaEnabled = 0;
    uint16_t width = 0;
    uint16_t height = 0;
    uint8_t wrapS = 0;
    uint8_t wrapT = 0;
    uint8_t paletteEnabled = 0;
    uint8_t paletteFormat = 0;
    uint16_t paletteNumEntries = 0;
    uint32_t paletteOffset = 0;
    uint8_t mipmapEnabled = 0;
    uint8_t edgeLODEnabled = 0;
    uint8_t biasClampEnabled = 0;
    uint8_t maxAnisotropy = 0;
    uint8_t minFilter = 0;
    uint8_t magFilter = 0;
    int8_t minLOD = 0;
    int8_t maxLOD = 0;
    uint8_t imageCount = 0;
    uint8_t unknown = 0;
    int16_t lodBias = 0;
    uint32_t dataOffset = 0;

    // Complete source bytes preserve gaps outside the typed header and data ranges.
    std::vector<uint8_t> fileBacking;
    std::vector<uint8_t> imageData;
    std::vector<uint16_t> paletteData;
};

void RegisterBti(esfa::interface::Registry& registry);

}
