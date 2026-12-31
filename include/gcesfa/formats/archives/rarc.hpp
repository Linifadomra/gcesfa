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

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// RARC Directory Node Header (0x10 bytes).
struct RarcNode {
    uint32_t type = 0;                     ///< Four-character code folder type ('ROOT', 'TIMG', 'BMD ')
    uint32_t nameOffset = 0;               ///< Offset into string table
    uint16_t nameHash = 0;                 ///< Directory name hash
    uint16_t numEntries = 0;               ///< Number of file entries in this directory
    uint32_t firstFileIndex = 0;           ///< Index into file entries array
    std::string name;                      ///< Resolved directory name string
};

// RARC File Entry Header (0x14 bytes).
struct RarcFileEntry {
    uint16_t fileId = 0xFFFF;              ///< Resource file ID (0xFFFF for subdirectories)
    uint16_t nameHash = 0;                 ///< File name hash
    uint8_t typeFlags = 0;                 ///< Entry type flags: 0x01 = file, 0x02 = directory, 0x04 = compressed, 0x11 = standard file
    uint32_t nameOffset = 0;               ///< 24-bit offset into string table
    uint32_t dataOffset = 0;               ///< Offset into file data block (or directory node index if directory)
    uint32_t dataSize = 0;                 ///< File data size in bytes (or node size if directory)
    uint32_t reserved = 0;                 ///< Reserved alignment field (0)
    std::string name;                      ///< Resolved file or directory name string

    std::span<const uint8_t> data;         ///< File binary payload span (view into mapped memory or ownedBuffer)
    std::vector<uint8_t> ownedBuffer;      ///< Owning storage when payload is modified / decompressed

    void SetView(std::span<const uint8_t> span) {
        ownedBuffer.clear();
        data = span;
    }

    void SetOwned(std::vector<uint8_t> bytes) {
        ownedBuffer = std::move(bytes);
        data = std::span<const uint8_t>(ownedBuffer.data(), ownedBuffer.size());
    }
};

// U8 Archive Node Header (0x0C bytes).
struct U8Node {
    uint8_t type = 0;                      ///< Node type (0x00 = file, 0x01 = directory)
    uint32_t nameOffset = 0;               ///< 24-bit offset into string table
    uint32_t dataOffset = 0;               ///< File: absolute offset to data; Directory: parent directory index
    uint32_t size = 0;                     ///< File: data size; Directory: next node index (or total nodes for root)
    std::string name;                      ///< Resolved node name string

    std::span<const uint8_t> data;         ///< File payload span (view into mapped memory or ownedBuffer)
    std::vector<uint8_t> ownedBuffer;      ///< Owning storage when payload is modified / decompressed

    void SetView(std::span<const uint8_t> span) {
        ownedBuffer.clear();
        data = span;
    }

    void SetOwned(std::vector<uint8_t> bytes) {
        ownedBuffer = std::move(bytes);
        data = std::span<const uint8_t>(ownedBuffer.data(), ownedBuffer.size());
    }
};

// Top-Level Asset Representation for .arc and .szs (RARC / U8) archive files.
class RarcArchive : public esfa::interface::ParsedAsset {
public:
    bool isU8 = false;                     ///< True if loaded from U8 archive format

    // Memory holder keeping mmap or decompressed memory alive
    std::shared_ptr<void> mappedMemoryHolder; ///< Keeps mmap / backing resources alive
    std::vector<uint8_t> backingStorage;      ///< Decompressed root or in-memory backing storage

    // U8 Archive Fields
    uint32_t u8RootNodeOffset = 0x20;      ///< U8 root node offset
    uint32_t u8HeaderSize = 0;             ///< U8 header size in bytes
    uint32_t u8DataOffset = 0;             ///< U8 data offset
    uint8_t u8Reserved[16] = {0};          ///< U8 reserved header padding (16 bytes)
    std::vector<U8Node> u8Nodes;           ///< U8 archive hierarchy nodes

    // RARC Header and Data Info
    uint32_t signature = 0x52415243;       ///< Magic signature 'RARC' (0x52415243)
    uint32_t fileLength = 0;               ///< Total file size in bytes
    uint32_t headerLength = 0x20;          ///< Size of header (0x20 bytes)
    uint32_t fileDataOffset = 0;           ///< Offset to file data section
    uint32_t fileDataLength = 0;           ///< Length of file data section in bytes
    uint32_t mramSize = 0;                 ///< Memory RAM buffer size
    uint32_t aramSize = 0;                 ///< Audio RAM buffer size
    uint32_t dvdSize = 0;                  ///< DVD disk buffer size

    uint32_t numNodes = 0;                 ///< Number of directory nodes
    uint32_t nodeOffset = 0x20;            ///< Offset to node directory table
    uint32_t numFileEntries = 0;           ///< Number of file entries
    uint32_t fileEntryOffset = 0;          ///< Offset to file entry table
    uint32_t stringTableLength = 0;        ///< Length of string table in bytes
    uint32_t stringTableOffset = 0;        ///< Offset to string table
    uint16_t nextFreeFileId = 0;           ///< Next available free file ID
    uint8_t syncFileIdsAndIndices = 0;     ///< Synchronize file IDs and indices flag
    uint8_t reservedInfo[5] = {0};         ///< Reserved alignment padding (5 bytes)

    std::vector<RarcNode> nodes;           ///< Directory nodes
    std::vector<RarcFileEntry> fileEntries;///< File entries
    std::vector<uint8_t> stringTable;      ///< String table byte pool
    bool isRawPassthrough = false;         ///< @nodoc True when input is passed through unmodified (including 0-byte)
    std::span<const uint8_t> rawPassthrough; ///< Raw passthrough data payload span
    std::vector<uint8_t> ownedRawPassthrough; ///< Owned copy backing rawPassthrough
};

void SwapRarcInPlace(uint8_t* data, size_t size, bool dataIsBigEndian = true);

void RegisterRarc(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
