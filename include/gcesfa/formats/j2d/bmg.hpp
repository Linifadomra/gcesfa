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

// Message File Header (0x20 bytes).
struct BmgHeader {
    uint64_t magic = 0x4D455347626D6731ULL; ///< Magic identifier 'MESGbmg1' (8 bytes)
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t sectionNum = 0;                ///< Number of sections in file
    uint8_t encoding = 1;                   ///< Text encoding (1 = CP1252, 2 = UTF-16BE, 3 = Shift-JIS, 4 = UTF-8)
    uint8_t padding[15] = {0};              ///< Header padding to 0x20 bytes
};

// Message Info Entry (0x14 bytes).
struct BmgInf1Entry {
    uint32_t stringOffset = 0;              ///< Byte offset to message string in DAT1/STR1 data section
    uint16_t messageId = 0;                 ///< Message ID
    uint16_t eventLabelId = 0;              ///< Event flow label identifier
    uint8_t seSpeaker = 0;                  ///< Sound effect speaker ID
    uint8_t fukiKind = 0;                   ///< Balloon / dialogue window style
    uint8_t outputType = 0;                 ///< Dialogue output mode
    uint8_t fukiPosType = 0;                ///< Dialogue balloon placement position
    uint8_t subMsgIndex = 0xFF;             ///< Sub-message or item variant index (0xFF = none)
    uint8_t arrange = 0;                    ///< Text alignment arrangement (0 = left, 1 = center)
    uint8_t seMood = 0;                     ///< Sound effect mood / pitch modulation
    uint8_t cameraId = 0;                   ///< Camera animation ID
    uint8_t baseAnmId = 0;                  ///< Speaker base animation ID
    uint8_t faceAnmId = 0;                  ///< Speaker facial animation ID
    uint16_t boxLineCount = 0;              ///< Textbox line count limit (high byte: lines 1, 4, 9)
    uint16_t unitSingular = 0;              ///< Unit name singular form
    uint16_t unitPlural = 0;                ///< Unit name plural form
    std::vector<uint8_t> extra;             ///< Extra entry attributes if entrySize > 0x14
};

// Message Info Block (0x10 bytes).
struct BmgInf1Block {
    uint32_t tag = 0x494E4631;              ///< FourCC section tag 'INF1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t entryNum = 0;                  ///< Number of message entries in section
    uint16_t entrySize = 0;                 ///< Size of each message info entry in bytes (typically 0x14)
    uint32_t padding = 0;                   ///< Alignment padding
    std::vector<BmgInf1Entry> entries;      ///< Message metadata entries
    std::vector<uint8_t> extraPadding;      ///< Section padding bytes
};

// Raw Message Data Block (0x08 bytes).
struct BmgDat1Block {
    uint32_t tag = 0x44415431;              ///< FourCC section tag 'DAT1'
    uint32_t size = 0;                      ///< Block size in bytes
    std::vector<uint8_t> data;              ///< Message text string pool payload
};

// Raw Message String Block (0x08 bytes).
struct BmgStr1Block {
    uint32_t tag = 0x53545231;              ///< FourCC section tag 'STR1'
    uint32_t size = 0;                      ///< Block size in bytes
    std::vector<uint8_t> data;              ///< Message text string pool payload
};

// Message ID List Block (0x10 bytes).
struct BmgMid1Block {
    uint32_t tag = 0x4D494431;              ///< FourCC section tag 'MID1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t entryNum = 0;                  ///< Number of message ID entries
    uint8_t format = 0;                     ///< ID entry format
    uint8_t padding = 0;                    ///< Alignment padding
    uint32_t reserved = 0;                  ///< Reserved field
    std::vector<uint32_t> messageIDs;       ///< List of unique message IDs
    std::vector<uint8_t> extraPadding;      ///< Section padding bytes
};

// Dialogue Flow Node (0x08 bytes).
struct BmgFlowNode {
    uint8_t type = 0;                       ///< Flow node type (0 = branch, 1 = event, 2 = jump)
    uint8_t field01 = 0;                    ///< Node flags or action index
    uint16_t msgIndex = 0;                  ///< Message index in INF1 table
    uint16_t nextNodeIndex = 0;             ///< Default next node index in flow graph
    uint16_t param = 0;                     ///< Flow condition parameter or branch index
};

// Dialogue Flow Block (0x10 bytes).
struct BmgFlw1Block {
    uint32_t tag = 0x464C5731;              ///< FourCC section tag 'FLW1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t nodeNum = 0;                   ///< Number of flow nodes in table
    uint16_t branchNum = 0;                 ///< Number of branch table entries
    uint32_t padding = 0;                   ///< Alignment padding
    std::vector<BmgFlowNode> nodes;         ///< Dialogue flow nodes
    std::vector<uint16_t> branches;         ///< Branch target indices
    std::vector<uint8_t> extraPadding;      ///< Section padding bytes
};

// Dialogue Flow Info Entry (0x08 bytes).
struct BmgFli1Entry {
    uint32_t labelId = 0;                   ///< Flow label identifier in the upper 16 bits
    uint16_t nodeIndex = 0;                 ///< Entry node index into the FLW1 node table
    uint16_t padding = 0;                   ///< Alignment padding
};

// Dialogue Flow Info Block (0x10 bytes).
struct BmgFli1Block {
    uint32_t tag = 0x464C4931;              ///< FourCC section tag 'FLI1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t entryNum = 0;                  ///< Number of entries in table
    uint8_t entrySize = 0;                  ///< Size of each entry in bytes
    uint8_t padding = 0;                    ///< Alignment padding
    uint32_t reserved = 0;                  ///< Reserved field
    std::vector<BmgFli1Entry> entries;      ///< Flow label lookup entries
    std::vector<uint8_t> data;              ///< Trailing payload not covered by entries
};

// Generic Message Block Header (0x08 bytes).
struct BmgGenericBlock {
    uint32_t tag = 0;                       ///< FourCC section tag
    uint32_t size = 0;                      ///< Block size in bytes
    std::vector<uint8_t> data;              ///< Raw block payload
};

// Tagged section item
struct BmgBlockItem {
    uint32_t tag = 0;                          ///< FourCC section tag ('INF1', 'DAT1', ...)
    BmgBlockKind kind = BmgBlockKind::Generic; ///< Decoded section kind discriminator

    BmgInf1Block inf1;                      ///< Message info section (valid when kind == Inf1)
    BmgDat1Block dat1;                      ///< Message text data pool (kind == Dat1)
    BmgStr1Block str1;                      ///< Message string pool (kind == Str1)
    BmgMid1Block mid1;                      ///< Message ID list (kind == Mid1)
    BmgFlw1Block flw1;                      ///< Dialogue flow nodes (kind == Flw1)
    BmgFli1Block fli1;                      ///< Dialogue flow labels (kind == Fli1)
    BmgGenericBlock generic;                ///< Unrecognised/raw section (kind == Generic)
};

// Top-Level Asset Representation for .bmg files.
class BmgFile : public esfa::interface::ParsedAsset {
public:
    BmgHeader header;                       ///< Message file header (0x20 bytes)
    std::vector<BmgBlockItem> blocks;       ///< Message text and metadata sections
};

void RegisterBmg(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
