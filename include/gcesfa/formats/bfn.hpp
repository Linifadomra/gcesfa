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

#include <cstdint>
#include <memory>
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

struct BfnHeader {
    uint64_t magic = 0x464F4E5462666E31ULL; // 'FONT' 'bfn1'
    uint32_t fileSize = 0;
    uint32_t blockNum = 0;
    uint8_t padding[16] = {0};
};

struct BfnInf1Block {
    uint32_t tag = 0x494E4631;              // 'INF1'
    uint32_t size = 0;
    uint16_t fontType = 0;
    uint16_t ascent = 0;
    uint16_t descent = 0;
    uint16_t width = 0;
    uint16_t leading = 0;
    uint16_t defaultCode = 0;
    std::vector<uint8_t> extra;
};

struct BfnWid1Block {
    uint32_t tag = 0x57494431;              // 'WID1'
    uint32_t size = 0;
    uint16_t startCode = 0;
    uint16_t endCode = 0;
    std::vector<uint8_t> data;              // Width table, 2 bytes per character
};

struct BfnMap1Block {
    uint32_t tag = 0x4D415031;              // 'MAP1'
    uint32_t size = 0;
    uint16_t mappingMethod = 0;
    uint16_t startCode = 0;
    uint16_t endCode = 0;
    uint16_t numEntries = 0;
    uint16_t leading = 0;
    std::vector<uint8_t> data;              // Map entries
};

struct BfnGly1Block {
    uint32_t tag = 0x474C5931;              // 'GLY1'
    uint32_t size = 0;
    uint16_t startCode = 0;
    uint16_t endCode = 0;
    uint16_t cellWidth = 0;
    uint16_t cellHeight = 0;
    uint32_t textureSize = 0;
    uint16_t textureFormat = 0;
    uint16_t numRows = 0;
    uint16_t numColumns = 0;
    uint16_t textureWidth = 0;
    uint16_t textureHeight = 0;
    uint16_t padding = 0;
    std::vector<uint8_t> data;              // Glyph texture data
};

struct BfnGenericBlock {
    uint32_t tag = 0;
    uint32_t size = 0;
    std::vector<uint8_t> data;
};

struct BfnBlockItem {
    uint32_t tag = 0;
    BfnBlockKind kind = BfnBlockKind::Generic;

    BfnInf1Block inf1;
    BfnWid1Block wid1;
    BfnMap1Block map1;
    BfnGly1Block gly1;
    BfnGenericBlock generic;
};

class BfnFile : public esfa::interface::ParsedAsset {
public:
    BfnHeader header;
    std::vector<BfnBlockItem> blocks;
};

void RegisterBfn(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
