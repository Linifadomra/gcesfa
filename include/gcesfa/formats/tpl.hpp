#pragma once

/**
 * @file tpl.hpp
 *
 * Data model and reader/writer for the Nintendo TPL (Texture Palette Library)
 * format.
 *
 * References:
 *  - https://mkwiiki.org/wiki/TPL_(File_Format)
 */

#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// File header (0x0C bytes).
struct TplHeader {
    uint32_t identifier = 0;       ///< File identifier, 0x0020AF30
    uint32_t imageCount = 0;       ///< Number of images
    uint32_t imageTableOffset = 0; ///< Offset to the image offset table
};

// Image offset table entry (0x08 bytes), one per image.
struct TplImageDescriptor {
    uint32_t imageHeaderOffset = 0;   ///< Offset to the image header
    uint32_t paletteHeaderOffset = 0; ///< Offset to the palette header, or 0
};

// Palette header (0x0C bytes), only present for paletted formats.
struct TplPaletteHeader {
    uint16_t entryCount = 0;  ///< Palette entry count
    uint8_t unpacked = 0;     ///< Unpacked flag
    uint8_t padding = 0;      ///< Padding
    uint32_t format = 0;      ///< Palette format, 0 IA8, 1 RGB565, 2 RGB5A3
    uint32_t dataOffset = 0;  ///< Offset to the palette data
};

// Image header (0x24 bytes).
struct TplImageHeader {
    uint16_t height = 0;        ///< Image height
    uint16_t width = 0;         ///< Image width
    uint32_t format = 0;        ///< Image format
    uint32_t dataOffset = 0;    ///< Offset to the image data
    uint32_t wrapS = 0;         ///< Horizontal wrap mode
    uint32_t wrapT = 0;         ///< Vertical wrap mode
    uint32_t minFilter = 0;     ///< Minification filter
    uint32_t magFilter = 0;     ///< Magnification filter
    float lodBias = 0.0f;       ///< LOD bias
    uint8_t edgeLodEnable = 0;  ///< Edge LOD enable
    uint8_t minLod = 0;         ///< Minimum LOD
    uint8_t maxLod = 0;         ///< Maximum LOD
    uint8_t unpacked = 0;       ///< Unpacked flag
};

struct TplImageEntry {
    TplImageHeader header;
    bool hasPalette = false;
    TplPaletteHeader paletteHeader;
    std::vector<uint8_t> imageData;
    std::vector<uint8_t> paletteData;
};

struct TplFile : esfa::interface::ParsedAsset {
    TplHeader header;
    std::vector<TplImageEntry> images;
    std::vector<uint8_t> data;  ///< Raw file bytes
};

void RegisterTpl(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
