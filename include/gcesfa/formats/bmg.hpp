#pragma once

/**
 * @file bmg.hpp
 *
 * Data model and reader/writer for the Nintendo BMG (.bmg) message text format.
 *
 * References:
 *  - https://wiki.cloudmodding.com/zgcn/BMG
 *  - https://github.com/LagoLunatic/GCFT
 *  - JSystem JMessage specification (JMessage, JMSMesgEntry_c, dMsgFlow_c)
 */

#include <cstdint>
#include <memory>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

enum class BmgBlockKind {
    Inf1,
    Dat1,
    Str1,
    Mid1,
    Flw1,
    Fli1,
    Generic,
};

struct BmgHeader {
    uint64_t magic = 0x4D455347626D6731ULL; // 'MESGbmg1'
    uint32_t fileSize = 0;
    uint32_t sectionNum = 0;
    uint8_t encoding = 1;                   // 1 = CP1252, 2 = UTF-16BE, 3 = Shift-JIS, 4 = UTF-8
    uint8_t padding[15] = {0};
};

struct BmgInf1Entry {
    uint32_t stringOffset = 0;
    uint16_t messageId = 0;
    uint16_t eventLabelId = 0;
    uint8_t seSpeaker = 0;
    uint8_t fukiKind = 0;
    uint8_t outputType = 0;
    uint8_t fukiPosType = 0;
    uint8_t subMsgIndex = 0xFF;             // 0x0C: Sub-message or item variant index (0xFF = none)
    uint8_t arrange = 0;                    // 0x0D: Text alignment arrangement (0 = left, 1 = center)
    uint8_t seMood = 0;
    uint8_t cameraId = 0;
    uint8_t baseAnmId = 0;
    uint8_t faceAnmId = 0;
    uint16_t boxLineCount = 0;              // 0x12: Textbox line count limit (high byte: lines 1, 4, 9)
    std::vector<uint8_t> extra;
};

struct BmgInf1Block {
    uint32_t tag = 0x494E4631;              // 'INF1'
    uint32_t size = 0;
    uint16_t entryNum = 0;
    uint16_t entrySize = 0;
    uint32_t padding = 0;
    std::vector<BmgInf1Entry> entries;
    std::vector<uint8_t> extraPadding;
};

struct BmgDat1Block {
    uint32_t tag = 0x44415431;              // 'DAT1'
    uint32_t size = 0;
    std::vector<uint8_t> data;
};

struct BmgStr1Block {
    uint32_t tag = 0x53545231;              // 'STR1'
    uint32_t size = 0;
    std::vector<uint8_t> data;
};

struct BmgMid1Block {
    uint32_t tag = 0x4D494431;              // 'MID1'
    uint32_t size = 0;
    uint16_t entryNum = 0;
    uint8_t format = 0;
    uint8_t padding = 0;
    uint32_t reserved = 0;
    std::vector<uint32_t> messageIDs;
    std::vector<uint8_t> extraPadding;
};

struct BmgFlowNode {
    uint8_t type = 0;
    uint8_t field01 = 0;
    uint16_t msgIndex = 0;
    uint16_t nextNodeIndex = 0;
    uint16_t param = 0;
};

struct BmgFlw1Block {
    uint32_t tag = 0x464C5731;              // 'FLW1'
    uint32_t size = 0;
    uint16_t nodeNum = 0;
    uint16_t branchNum = 0;
    uint32_t padding = 0;
    std::vector<BmgFlowNode> nodes;
    std::vector<uint16_t> branches;
    std::vector<uint8_t> extraPadding;
};

struct BmgFli1Block {
    uint32_t tag = 0x464C4931;              // 'FLI1'
    uint32_t size = 0;
    uint16_t entryNum = 0;
    uint16_t entrySize = 0;
    uint32_t padding = 0;
    std::vector<uint8_t> data;
};

struct BmgGenericBlock {
    uint32_t tag = 0;
    uint32_t size = 0;
    std::vector<uint8_t> data;
};

struct BmgBlockItem {
    uint32_t tag = 0;
    BmgBlockKind kind = BmgBlockKind::Generic;

    BmgInf1Block inf1;
    BmgDat1Block dat1;
    BmgStr1Block str1;
    BmgMid1Block mid1;
    BmgFlw1Block flw1;
    BmgFli1Block fli1;
    BmgGenericBlock generic;
};

class BmgFile : public esfa::interface::ParsedAsset {
public:
    BmgHeader header;
    std::vector<BmgBlockItem> blocks;
};

void RegisterBmg(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
