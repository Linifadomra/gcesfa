#pragma once

/**
 * @file rarc.hpp
 *
 * Data model and reader/writer for the Nintendo RARC (.arc) archive format.
 *
 * References:
 *  - http://wiki.tockdom.com/wiki/RARC_(File_Format)
 *  - JSystem JKRArchive / JKRMemArchive specification
 */

#include <cstdint>
#include <string>
#include <vector>
#include <memory>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

struct RarcNode {
    uint32_t type = 0;             // Four-character code ('ROOT', 'TIMG', 'BMD ')
    uint32_t nameOffset = 0;       // Offset into string table
    uint16_t nameHash = 0;         // Name hash
    uint16_t numEntries = 0;       // Number of file entries in this directory
    uint32_t firstFileIndex = 0;   // Index into file entries array
    std::string name;              // Resolved directory name
};

struct RarcFileEntry {
    uint16_t fileId = 0xFFFF;      // Resource ID (0xFFFF for directories)
    uint16_t nameHash = 0;         // Name hash
    uint8_t typeFlags = 0;         // Flags: 0x01 = file, 0x02 = directory, 0x04 = compressed, 0x11 = standard file
    uint32_t nameOffset = 0;       // 24-bit offset into string table
    uint32_t dataOffset = 0;       // Offset into file data block (or node index if directory)
    uint32_t dataSize = 0;         // Data size in bytes (or node size if directory)
    uint32_t reserved = 0;         // Reserved (0)
    std::string name;              // Resolved file/directory name
    std::vector<uint8_t> data;     // File payload
};

struct U8Node {
    uint8_t type = 0;              // 0x00 = file, 0x01 = directory
    uint32_t nameOffset = 0;       // 24-bit offset into string table
    uint32_t dataOffset = 0;       // File: absolute offset to data; Dir: parent directory index
    uint32_t size = 0;             // File: data size; Dir: next node index (or total nodes for root)
    std::string name;
    std::vector<uint8_t> data;     // File payload (if file)
};

class RarcArchive : public esfa::interface::ParsedAsset {
public:
    bool isU8 = false;

    // U8 Archive Fields
    uint32_t u8RootNodeOffset = 0x20;
    uint32_t u8HeaderSize = 0;
    uint32_t u8DataOffset = 0;
    uint8_t u8Reserved[16] = {0};
    std::vector<U8Node> u8Nodes;

    // RARC Header (SArcHeader)
    uint32_t signature = 0x52415243; // 'RARC'
    uint32_t fileLength = 0;
    uint32_t headerLength = 0x20;
    uint32_t fileDataOffset = 0;
    uint32_t fileDataLength = 0;
    uint32_t mramSize = 0;
    uint32_t aramSize = 0;
    uint32_t dvdSize = 0;

    // Data Info (SArcDataInfo)
    uint32_t numNodes = 0;
    uint32_t nodeOffset = 0x20;
    uint32_t numFileEntries = 0;
    uint32_t fileEntryOffset = 0;
    uint32_t stringTableLength = 0;
    uint32_t stringTableOffset = 0;
    uint16_t nextFreeFileId = 0;
    uint8_t syncFileIdsAndIndices = 0;
    uint8_t reservedInfo[5] = {0};

    std::vector<RarcNode> nodes;
    std::vector<RarcFileEntry> fileEntries;
    std::vector<uint8_t> stringTable;
    std::vector<uint8_t> rawPassthrough;
};

void RegisterRarc(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
