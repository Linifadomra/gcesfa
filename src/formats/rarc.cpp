/**
 * @file rarc.cpp
 *
 * Reader/writer for the Nintendo RARC (.arc) archive format.
 * Delegates inner asset swapping to formats registered in the ESFA registry.
 */

#include <algorithm>
#include <cctype>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string_view>

#include "gcesfa/formats/rarc.hpp"
#include "gcesfa/context.hpp"
#include "gcesfa/logger.hpp"

#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "esfa/interface/registry.hpp"

namespace {

static inline size_t Align32(size_t val) {
    return (val + 31) & ~static_cast<size_t>(31);
}

static std::string GetExtension(std::string_view filename) {
    auto dot = filename.rfind('.');
    if (dot == std::string_view::npos || dot + 1 >= filename.size()) {
        return "";
    }
    std::string ext(filename.substr(dot + 1));
    for (char& c : ext) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return ext;
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseRarc(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& ctx)
{
    auto rarc = std::make_shared<gcesfa::formats::RarcArchive>();

    // 1. Read SArcHeader (0x20 bytes)
    rarc->signature        = reader.ReadUInt32();
    rarc->fileLength       = reader.ReadUInt32();
    rarc->headerLength     = reader.ReadUInt32();
    rarc->fileDataOffset   = reader.ReadUInt32();
    rarc->fileDataLength   = reader.ReadUInt32();
    rarc->mramSize         = reader.ReadUInt32();
    rarc->aramSize         = reader.ReadUInt32();
    rarc->dvdSize          = reader.ReadUInt32();

    if (rarc->signature != 0x52415243) { // 'RARC'
        throw std::runtime_error("ParseRarc: Invalid signature, expected 'RARC'");
    }

    // 2. Read SArcDataInfo (0x20 bytes) at headerLength
    reader.Seek(static_cast<int64_t>(rarc->headerLength), esfa::stream::SeekOffsetType::Start);
    rarc->numNodes                = reader.ReadUInt32();
    rarc->nodeOffset              = reader.ReadUInt32();
    rarc->numFileEntries          = reader.ReadUInt32();
    rarc->fileEntryOffset         = reader.ReadUInt32();
    rarc->stringTableLength       = reader.ReadUInt32();
    rarc->stringTableOffset       = reader.ReadUInt32();
    rarc->nextFreeFileId          = reader.ReadUInt16();
    rarc->syncFileIdsAndIndices   = reader.ReadUByte();
    reader.Read(reinterpret_cast<char*>(rarc->reservedInfo), 5);

    // 3. Read Nodes
    const uint32_t absNodeOffset = rarc->headerLength + rarc->nodeOffset;
    reader.Seek(static_cast<int64_t>(absNodeOffset), esfa::stream::SeekOffsetType::Start);
    rarc->nodes.resize(rarc->numNodes);

    for (uint32_t i = 0; i < rarc->numNodes; ++i) {
        auto& node = rarc->nodes[i];
        node.type           = reader.ReadUInt32();
        node.nameOffset     = reader.ReadUInt32();
        node.nameHash       = reader.ReadUInt16();
        node.numEntries     = reader.ReadUInt16();
        node.firstFileIndex = reader.ReadUInt32();
    }

    // 4. Read File Entries
    const uint32_t absFileEntryOffset = rarc->headerLength + rarc->fileEntryOffset;
    reader.Seek(static_cast<int64_t>(absFileEntryOffset), esfa::stream::SeekOffsetType::Start);
    rarc->fileEntries.resize(rarc->numFileEntries);

    for (uint32_t i = 0; i < rarc->numFileEntries; ++i) {
        auto& entry = rarc->fileEntries[i];
        entry.fileId     = reader.ReadUInt16();
        entry.nameHash   = reader.ReadUInt16();
        uint32_t flagsAndOffset = reader.ReadUInt32();
        entry.typeFlags  = static_cast<uint8_t>((flagsAndOffset >> 24) & 0xFF);
        entry.nameOffset = flagsAndOffset & 0x00FFFFFF;
        entry.dataOffset = reader.ReadUInt32();
        entry.dataSize   = reader.ReadUInt32();
        entry.reserved   = reader.ReadUInt32();
    }

    // 5. Read String Table
    const uint32_t absStringTableOffset = rarc->headerLength + rarc->stringTableOffset;
    reader.Seek(static_cast<int64_t>(absStringTableOffset), esfa::stream::SeekOffsetType::Start);
    rarc->stringTable.resize(rarc->stringTableLength);
    if (rarc->stringTableLength > 0) {
        reader.Read(reinterpret_cast<char*>(rarc->stringTable.data()),
                    static_cast<int32_t>(rarc->stringTableLength));
    }

    // Helper to resolve string table offsets
    auto getString = [&](uint32_t offset) -> std::string {
        if (offset >= rarc->stringTable.size()) return "";
        const char* str = reinterpret_cast<const char*>(rarc->stringTable.data() + offset);
        return std::string(str);
    };

    for (auto& node : rarc->nodes) {
        node.name = getString(node.nameOffset);
    }
    for (auto& entry : rarc->fileEntries) {
        entry.name = getString(entry.nameOffset);
    }

    // 6. Read File Payloads
    const uint32_t absFileDataBase = rarc->headerLength + rarc->fileDataOffset;

    for (auto& entry : rarc->fileEntries) {
        bool isDirectory = (entry.typeFlags & 0x02) != 0;
        if (isDirectory || entry.dataSize == 0) {
            continue;
        }

        const uint32_t fileAbsOffset = absFileDataBase + entry.dataOffset;
        reader.Seek(static_cast<int64_t>(fileAbsOffset), esfa::stream::SeekOffsetType::Start);
        entry.data.resize(entry.dataSize);
        reader.Read(reinterpret_cast<char*>(entry.data.data()), static_cast<int32_t>(entry.dataSize));
    }

    // 7. Delegate nested format swaps via ESFA Registry
    esfa::interface::Registry* registry = nullptr;
    if (ctx.has_value()) {
        try {
            if (ctx.type() == typeid(gcesfa::GcContext)) {
                registry = std::any_cast<gcesfa::GcContext>(&ctx)->registry;
            } else if (ctx.type() == typeid(esfa::interface::Registry*)) {
                registry = std::any_cast<esfa::interface::Registry*>(ctx);
            }
        } catch (...) {
            registry = nullptr;
        }
    }

    if (registry && reader.GetEndianness() != esfa::bit::Endianness::Native) {
        for (auto& entry : rarc->fileEntries) {
            bool isDirectory = (entry.typeFlags & 0x02) != 0;
            if (isDirectory || entry.data.empty()) {
                continue;
            }

            std::string ext = GetExtension(entry.name);
            if (ext.empty() || !registry->ContainsReader(ext)) {
                // Check for embedded RARC magic ('RARC')
                if (entry.data.size() >= 4 &&
                    entry.data[0] == 'R' && entry.data[1] == 'A' &&
                    entry.data[2] == 'R' && entry.data[3] == 'C')
                {
                    ext = "arc";
                }
            }
            if (!ext.empty() && registry->ContainsReader(ext) && registry->ContainsWriter(ext)) {
                try {
                    gcesfa::log(
                        gcesfa::LogLevel::Debug,
                        "[GCESFA] RARC swapping nested asset '%s' (%s)",
                        entry.name.c_str(), ext.c_str());

                    // 7a. Parse nested asset from memory in the source endianness
                    auto inStream = std::make_shared<esfa::stream::MemoryStream>(entry.data);
                    esfa::binary::Reader innerReader(inStream);
                    innerReader.SetEndianness(reader.GetEndianness());

                    esfa::interface::AssetMeta innerMeta;
                    innerMeta.name = ext;
                    innerMeta.offset = 0;
                    innerMeta.size = static_cast<uint32_t>(entry.data.size());
                    innerMeta.sourceFile = meta.sourceFile / entry.name;

                    std::any innerCtx = ctx;
                    auto innerParsed = registry->Parse(ext, innerReader, innerMeta, innerCtx);

                    // 7b. Export nested asset to memory in Native/Little Endian
                    auto outStream = std::make_shared<esfa::stream::MemoryStream>();
                    esfa::binary::Writer innerWriter(outStream);
                    innerWriter.SetEndianness(esfa::bit::Endianness::Native);

                    registry->Export(ext, innerWriter, innerParsed, innerCtx);
                    innerWriter.Close();

                    // 7c. Update payload buffer
                    entry.data = outStream->GetBuffer();
                    entry.dataSize = static_cast<uint32_t>(entry.data.size());
                } catch (const std::exception& e) {
                    gcesfa::log(
                        gcesfa::LogLevel::Warning,
                        "[GCESFA] Failed to swap nested asset '%s' in '%s': %s",
                        entry.name.c_str(), meta.sourceFile.string().c_str(), e.what());
                }
            }
        }
    }

    return rarc;
}

void ExportRarc(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto rarc = std::static_pointer_cast<gcesfa::formats::RarcArchive>(asset);

    // 1. Calculate Layout Offsets
    const uint32_t headerLength = 0x20;
    const uint32_t dataInfoLength = 0x20;
    const uint32_t nodeTableOffset = dataInfoLength;
    const uint32_t nodeTableSize = static_cast<uint32_t>(rarc->nodes.size() * 0x10);

    const uint32_t fileEntryOffset = nodeTableOffset + nodeTableSize;
    const uint32_t fileEntryTableSize = static_cast<uint32_t>(rarc->fileEntries.size() * 0x14);

    const uint32_t stringTableOffset = fileEntryOffset + fileEntryTableSize;
    const uint32_t stringTableSize = static_cast<uint32_t>(rarc->stringTable.size());

    const uint32_t unalignedDataOffset = stringTableOffset + stringTableSize;
    const uint32_t fileDataOffset = static_cast<uint32_t>(Align32(unalignedDataOffset));

    // 2. Compute File Data Offsets and Total File Data Length
    uint32_t currentFileDataOffset = 0;
    for (auto& entry : rarc->fileEntries) {
        bool isDirectory = (entry.typeFlags & 0x02) != 0;
        if (isDirectory || entry.data.empty()) {
            continue;
        }

        currentFileDataOffset = static_cast<uint32_t>(Align32(currentFileDataOffset));
        entry.dataOffset = currentFileDataOffset;
        entry.dataSize = static_cast<uint32_t>(entry.data.size());
        currentFileDataOffset += entry.dataSize;
    }

    const uint32_t fileDataLength = static_cast<uint32_t>(Align32(currentFileDataOffset));
    const uint32_t totalFileLength = headerLength + fileDataOffset + fileDataLength;

    // 3. Write SArcHeader
    writer.Write(rarc->signature);
    writer.Write(totalFileLength);
    writer.Write(headerLength);
    writer.Write(fileDataOffset);
    writer.Write(fileDataLength);
    writer.Write(rarc->mramSize);
    writer.Write(rarc->aramSize);
    writer.Write(rarc->dvdSize);

    // 4. Write SArcDataInfo
    writer.Write(static_cast<uint32_t>(rarc->nodes.size()));
    writer.Write(nodeTableOffset);
    writer.Write(static_cast<uint32_t>(rarc->fileEntries.size()));
    writer.Write(fileEntryOffset);
    writer.Write(stringTableSize);
    writer.Write(stringTableOffset);
    writer.Write(rarc->nextFreeFileId);
    writer.Write(rarc->syncFileIdsAndIndices);
    writer.Write(reinterpret_cast<char*>(rarc->reservedInfo), 5);

    // 5. Write Nodes
    for (const auto& node : rarc->nodes) {
        writer.Write(node.type);
        writer.Write(node.nameOffset);
        writer.Write(node.nameHash);
        writer.Write(node.numEntries);
        writer.Write(node.firstFileIndex);
    }

    // 6. Write File Entries
    for (const auto& entry : rarc->fileEntries) {
        writer.Write(entry.fileId);
        writer.Write(entry.nameHash);
        uint32_t flagsAndOffset = (static_cast<uint32_t>(entry.typeFlags) << 24) |
                                  (entry.nameOffset & 0x00FFFFFF);
        writer.Write(flagsAndOffset);
        writer.Write(entry.dataOffset);
        writer.Write(entry.dataSize);
        writer.Write(entry.reserved);
    }

    // 7. Write String Table
    if (!rarc->stringTable.empty()) {
        writer.Write(reinterpret_cast<char*>(rarc->stringTable.data()),
                     rarc->stringTable.size());
    }

    // 8. Pad to File Data Base Offset
    size_t currentPos = headerLength + stringTableOffset + stringTableSize;
    size_t targetPos = headerLength + fileDataOffset;
    if (targetPos > currentPos) {
        std::vector<char> pad(targetPos - currentPos, 0);
        writer.Write(pad.data(), pad.size());
    }

    // 9. Write File Data Payloads with 32-byte Alignment
    size_t dataWritten = 0;
    for (auto& entry : rarc->fileEntries) {
        bool isDirectory = (entry.typeFlags & 0x02) != 0;
        if (isDirectory || entry.data.empty()) {
            continue;
        }

        size_t entryTarget = entry.dataOffset;
        if (entryTarget > dataWritten) {
            std::vector<char> pad(entryTarget - dataWritten, 0);
            writer.Write(pad.data(), pad.size());
            dataWritten = entryTarget;
        }

        writer.Write(reinterpret_cast<char*>(entry.data.data()), entry.data.size());
        dataWritten += entry.data.size();
    }

    // Pad file data block to total fileDataLength
    if (fileDataLength > dataWritten) {
        std::vector<char> pad(fileDataLength - dataWritten, 0);
        writer.Write(pad.data(), pad.size());
    }
}

} // anonymous namespace

void gcesfa::formats::RegisterRarc(esfa::interface::Registry& registry)
{
    registry.RegisterReader("arc", ParseRarc);
    registry.RegisterWriter("arc", ExportRarc);
    registry.RegisterReader("rarc", ParseRarc);
    registry.RegisterWriter("rarc", ExportRarc);
}
