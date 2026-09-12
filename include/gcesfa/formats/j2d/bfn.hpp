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

// One per-character width record
struct BfnWidthEntry {
    uint8_t leftBearing = 0;                ///< Left offset applied before drawing the glyph
    uint8_t advance = 0;                    ///< Horizontal advance to the next glyph
};

// Font Info Block (0x14 bytes, padded to 0x20).
struct BfnInf1Block {
    uint32_t tag = 0x494E4631;              ///< FourCC section tag 'INF1'
    uint32_t size = 0;                      ///< Block size in bytes (32-byte aligned)
    uint16_t fontType = 0;                  ///< Font glyph encoding (0 = 1-byte, 1 = 2-byte, 2 = Shift-JIS)
    uint16_t ascent = 0;                    ///< Font ascent in pixels
    uint16_t descent = 0;                   ///< Font descent in pixels
    uint16_t width = 0;                     ///< Default glyph advance width
    uint16_t leading = 0;                   ///< Default line spacing / leading
    uint16_t defaultCode = 0;               ///< Fallback default character code
};

// Font Character Width Block (0x0C bytes header + width table).
struct BfnWid1Block {
    uint32_t tag = 0x57494431;              ///< FourCC section tag 'WID1'
    uint32_t size = 0;                      ///< Block size in bytes (32-byte aligned)
    uint16_t startCode = 0;                 ///< First character code covered by this block
    uint16_t endCode = 0;                   ///< Last character code covered by this block
    std::vector<BfnWidthEntry> entries;     ///< Width records; (size - 0x0C) / 2 of them
};

// Font Character Map Block (0x12 bytes header + method-dependent table).
struct BfnMap1Block {
    uint32_t tag = 0x4D415031;              ///< FourCC section tag 'MAP1'
    uint32_t size = 0;                      ///< Block size in bytes (32-byte aligned)
    uint16_t mappingMethod = 0;             ///< Mapping method (0 = direct, 1 = Shift-JIS, 2 = index table, 3 = paired table)
    uint16_t startCode = 0;                 ///< First character code covered by the mapping
    uint16_t endCode = 0;                   ///< Last character code covered by the mapping
    uint16_t numEntries = 0;                ///< Number of entries in the mapping table
    uint16_t leading = 0;                   ///< Leading / base lead word
    std::vector<uint16_t> table;            ///< Mapping table
};

// Font Glyph Texture Block (0x20 bytes header + texture pages).
struct BfnGly1Block {
    uint32_t tag = 0x474C5931;                      ///< FourCC section tag 'GLY1'
    uint32_t size = 0;                              ///< Block size in bytes (32-byte aligned)
    uint16_t startCode = 0;                         ///< First glyph character code
    uint16_t endCode = 0;                           ///< Last glyph character code
    uint16_t cellWidth = 0;                         ///< Glyph cell width in pixels
    uint16_t cellHeight = 0;                        ///< Glyph cell height in pixels
    uint32_t textureSize = 0;                       ///< Byte size of one texture page
    uint16_t textureFormat = 0;                     ///< GX texture format (such as I4, I8, IA4)
    uint16_t numRows = 0;                           ///< Number of glyph rows per texture page
    uint16_t numColumns = 0;                        ///< Number of glyph columns per texture page
    uint16_t textureWidth = 0;                      ///< Texture page width in pixels
    uint16_t textureHeight = 0;                     ///< Texture page height in pixels
    uint16_t padding = 0;                           ///< Alignment padding
    std::vector<std::vector<uint8_t>> texturePages; ///< One encoded GX texture image per page
    std::vector<uint8_t> tail;                      ///< Bytes after the final full page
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
