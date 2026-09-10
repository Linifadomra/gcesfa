#pragma once

/**
 * @file bfn.hpp
 *
 * Data model and reader/writer for the Nintendo JSystem BFN (.bfn) binary font format.
 *
 * References:
 *  - https://wiki.cloudmodding.com/zgcn/BFN
 *  - JSystem JUtility (JUTResFont.h, JUTFont.h, ResFONT)
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

enum class BfnBlockKind {
    Inf1,
    Wid1,
    Map1,
    Gly1,
    Generic,
};

// Binary Font File Header (0x20 bytes).
struct BfnHeader {
    uint64_t magic = 0x464F4E5462666E31ULL; ///< Magic identifier 'FONTbfn1' (8 bytes)
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockNum = 0;                  ///< Number of sections/blocks in file
    std::array<uint8_t, 16> padding{};      ///< Header padding to 0x20 bytes
};

// Font Info Block (0x14 bytes).
struct BfnInf1Block {
    uint32_t tag = 0x494E4631;              ///< FourCC section tag 'INF1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t fontType = 0;                  ///< Font glyph encoding / type (0 for 1-byte, 1 for 2-byte, 2 for Shift-JIS)
    uint16_t ascent = 0;                    ///< Font ascent in pixels
    uint16_t descent = 0;                   ///< Font descent in pixels
    uint16_t width = 0;                     ///< Default glyph width
    uint16_t leading = 0;                   ///< Default line spacing / leading
    uint16_t defaultCode = 0;               ///< Fallback default character code
    std::vector<uint8_t> extra;             ///< Additional block data payload
};

// Font Character Width Block (0x0C bytes).
struct BfnWid1Block {
    uint32_t tag = 0x57494431;              ///< FourCC section tag 'WID1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t startCode = 0;                 ///< First character code in table
    uint16_t endCode = 0;                   ///< Last character code in table
    std::vector<uint8_t> data;              ///< Width table entries (2 bytes per character: kerning and width)
};

// Font Character Map Block (0x12 bytes).
struct BfnMap1Block {
    uint32_t tag = 0x4D415031;              ///< FourCC section tag 'MAP1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t mappingMethod = 0;             ///< Character mapping method (0 for direct, 1 for table, 2 for scan, 3 for UTF-16)
    uint16_t startCode = 0;                 ///< First character code in mapping
    uint16_t endCode = 0;                   ///< Last character code in mapping
    uint16_t numEntries = 0;                ///< Number of mapping entries in table
    uint16_t leading = 0;                   ///< Alignment or leading parameter
    std::vector<uint8_t> data;              ///< Character mapping table payload
};

// Font Glyph Texture Block (0x20 bytes).
struct BfnGly1Block {
    uint32_t tag = 0x474C5931;              ///< FourCC section tag 'GLY1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t startCode = 0;                 ///< First glyph character code
    uint16_t endCode = 0;                   ///< Last glyph character code
    uint16_t cellWidth = 0;                 ///< Glyph cell width in pixels
    uint16_t cellHeight = 0;                ///< Glyph cell height in pixels
    uint32_t textureSize = 0;               ///< Byte size of sheet texture
    uint16_t textureFormat = 0;             ///< GX texture format (such as I4, I8, IA4)
    uint16_t numRows = 0;                   ///< Number of glyph rows per texture sheet
    uint16_t numColumns = 0;                ///< Number of glyph columns per texture sheet
    uint16_t textureWidth = 0;              ///< Total texture sheet width in pixels
    uint16_t textureHeight = 0;             ///< Total texture sheet height in pixels
    uint16_t padding = 0;                   ///< Alignment padding
    std::vector<uint8_t> data;              ///< Raw encoded glyph texture sheets
};

// Generic Font Block Header (0x08 bytes).
struct BfnGenericBlock {
    uint32_t tag = 0;                       ///< FourCC section tag
    uint32_t size = 0;                      ///< Block size in bytes
    std::vector<uint8_t> data;              ///< Raw block data payload
};

// Tagged block item
struct BfnBlockItem {
    uint32_t tag = 0;                          ///< FourCC section tag ('INF1', 'WID1', ...)
    BfnBlockKind kind = BfnBlockKind::Generic; ///< Decoded block kind discriminator

    BfnInf1Block inf1;                      ///< Font info block (valid when kind == Inf1)
    BfnWid1Block wid1;                      ///< Character width block (valid when kind == Wid1)
    BfnMap1Block map1;                      ///< Character mapping block (valid when kind == Map1)
    BfnGly1Block gly1;                      ///< Glyph texture block (valid when kind == Gly1)
    BfnGenericBlock generic;                ///< Unrecognised/raw block (kind == Generic)
};

// Top-Level Asset Representation for .bfn files.
class BfnFile : public esfa::interface::ParsedAsset {
public:
    BfnHeader header;                       ///< File header (0x20 bytes)
    std::vector<BfnBlockItem> blocks;       ///< Font resource blocks
};

void RegisterBfn(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
