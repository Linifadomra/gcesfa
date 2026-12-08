#pragma once

/**
 * @file brfnt.hpp
 *
 * Data model and reader/writer for the NW4R binary font (BRFNT / RFNT) format.
 *
 * References:
 *  - https://mkwiiki.org/wiki/BRFNT_(File_Format)
 */

#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// File header (0x10 bytes).
struct RfntHeader {
    uint32_t signature = 0;   ///< File magic, 'RFNT'
    uint16_t byteOrder = 0;   ///< Byte order mark, 0xFEFF in big-endian files
    uint16_t version = 0;     ///< Format version
    uint32_t fileSize = 0;    ///< File length in bytes
    uint16_t finfOffset = 0;  ///< Offset to the FINF section
    uint16_t sectionNum = 0;  ///< Number of sections
};

// Section header (0x08 bytes), the magic is FINF, TGLP, CWDH or CMAP.
struct RfntSectionHeader {
    uint32_t magic = 0;  ///< Section magic
    uint32_t size = 0;   ///< Section length in bytes
};

// FINF section (0x20 bytes), general font settings.
struct RfntFinf {
    uint32_t magic = 0;             ///< Section magic, 'FINF'
    uint32_t size = 0;              ///< Section length in bytes
    uint8_t fontType = 0;           ///< 0 glyph, 1 NNGC texture
    uint8_t leading = 0;            ///< Space between lines
    uint16_t defaultGlyphIndex = 0; ///< Glyph used for a missing character
    uint8_t defaultLeftSpacing = 0; ///< Default left spacing
    uint8_t defaultGlyphWidth = 0;  ///< Default glyph width
    uint8_t defaultCharWidth = 0;   ///< Default character width
    uint8_t encoding = 0;           ///< 0 UTF-8, 1 UTF-16, 2 ShiftJIS, 3 CP1252
    uint32_t tglpOffset = 0;        ///< Offset to the TGLP section
    uint32_t cwdhOffset = 0;        ///< Offset to the CWDH section
    uint32_t cmapOffset = 0;        ///< Offset to the CMAP section
};

// TGLP section (0x18 bytes), the glyph sheet.
struct RfntTglp {
    uint32_t magic = 0;           ///< Section magic, 'TGLP'
    uint32_t size = 0;            ///< Section length in bytes
    uint8_t cellWidth = 0;        ///< Glyph cell width
    uint8_t cellHeight = 0;       ///< Glyph cell height
    uint8_t cellBaseline = 0;     ///< Glyph cell baseline
    uint8_t maxCharWidth = 0;     ///< Maximum character width
    uint32_t sheetSize = 0;       ///< Texture sheet size
    uint16_t sheetNum = 0;        ///< Number of texture sheets
    uint16_t sheetFormat = 0;     ///< Texture sheet format
    uint16_t sheetColumn = 0;     ///< Texture sheet column count
    uint16_t sheetRow = 0;        ///< Texture sheet row count
    uint16_t sheetWidth = 0;      ///< Texture sheet width
    uint16_t sheetHeight = 0;     ///< Texture sheet height
    uint32_t sheetDataOffset = 0; ///< Offset to the sheet image
};

// CWDH section header (0x08 bytes).
struct RfntCwdh {
    uint32_t magic = 0;       ///< Section magic, 'CWDH'
    uint32_t size = 0;        ///< Section length in bytes
    uint16_t firstGlyph = 0;  ///< First glyph index
    uint16_t lastGlyph = 0;   ///< Last glyph index
    uint32_t nextOffset = 0;  ///< Offset to the next CWDH section, or 0
};

// CMAP section header (0x0C bytes).
struct RfntCmap {
    uint32_t magic = 0;      ///< Section magic, 'CMAP'
    uint32_t size = 0;       ///< Section length in bytes
    uint16_t codeBegin = 0;  ///< First character code in the map
    uint16_t codeEnd = 0;    ///< Last character code in the map
    uint16_t mapping = 0;    ///< 0 direct, 1 table, 2 scan
};

class BrfntFile : public esfa::interface::ParsedAsset {
public:
    RfntHeader header;
    RfntFinf finf;
    RfntTglp tglp;
    bool hasTglp = false;
    std::vector<std::vector<uint8_t>> sheets;
    std::vector<uint8_t> data;  ///<@nodoc
};

void RegisterBrfnt(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
