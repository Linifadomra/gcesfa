#pragma once

/**
 * @file bti.hpp
 *
 * Data model for the .bti (Binary Texture Image) format used in GameCube JSystem titles.
 *
 * References:
 *  - http://amnoid.de/gc/bti.txt
 *  - https://www.lumasworkshop.com/wiki/BTI_(File_Format)
 *
 * All multi-byte integers in file streams are big-endian.
 */

#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// Binary Texture Image Header (0x20 bytes) and Asset Container.
class BtiImage : public esfa::interface::ParsedAsset
{
public:
    uint8_t  imageFormat       = 0; ///< Texture pixel format (0x00 for I4, 0x01 for I8, 0x02 for IA4, 0x03 for IA8, 0x04 for RGB565, 0x05 for RGB5A3, 0x06 for RGBA8, 0x08 for C4, 0x09 for C8, 0x0A for C14X2, 0x0E for CMPR)
    uint8_t  alphaSetting      = 0; ///< Alpha setting or enable flag (0 for disabled, 1 for enabled)
    uint16_t width             = 0; ///< Image width in pixels
    uint16_t height            = 0; ///< Image height in pixels
    uint8_t  wrapS             = 0; ///< Horizontal wrap mode (0 for clamp to edge, 1 for repeat, 2 for mirrored repeat)
    uint8_t  wrapT             = 0; ///< Vertical wrap mode (0 for clamp to edge, 1 for repeat, 2 for mirrored repeat)
    uint8_t  indexTexture      = 0; ///< Non-zero when the texture is palette indexed
    uint8_t  colorFormat       = 0; ///< Palette format for indexed textures (0 for IA8, 1 for RGB565, 2 for RGB5A3)
    uint16_t paletteNumEntries = 0; ///< Number of palette color entries
    uint32_t paletteOffset     = 0; ///< Absolute file offset to palette data
    uint8_t  mipmapEnabled     = 0; ///< Mipmap enabled flag
    uint8_t  doEdgeLOD         = 0; ///< Edge level of detail flag
    uint8_t  biasClamp         = 0; ///< Bias clamp flag
    uint8_t  maxAnisotropy     = 0; ///< Maximum anisotropy setting
    uint8_t  magFilter         = 0; ///< Magnification filter mode (0 for near, 1 for linear)
    uint8_t  minFilter         = 0; ///< Minification filter mode (0 for near, 1 for linear, 2 for near mip near, 3 for linear mip near, 4 for near mip linear, 5 for linear mip linear)
    int8_t   minLOD            = 0; ///< Minimum level of detail
    int8_t   maxLOD            = 0; ///< Maximum level of detail
    uint8_t  imageCount        = 0; ///< Mipmap count (total number of image levels, 1 for base image only)
    uint8_t  padding           = 0; ///< Reserved alignment padding
    uint16_t lodBias           = 0; ///< Level of detail bias
    uint32_t dataOffset        = 0; ///< Absolute file offset to raw texture image pixel data

    std::vector<uint8_t>  imageData;   ///< Raw encoded texture pixel data
    std::vector<uint8_t>  paletteData; ///< Palette color lookup table entries, kept big endian for the texture decoder
};

void RegisterBti(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
