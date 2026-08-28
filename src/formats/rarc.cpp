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
#include "gcesfa/utils/writer_utils.hpp"

namespace {

using gcesfa::utils::Align32;


static bool IsYaz0(const uint8_t* data, size_t size) {
    return size >= 16 && data[0] == 'Y' && data[1] == 'a' && data[2] == 'z' && data[3] == '0';
}

static std::vector<uint8_t> DecompressYaz0(const uint8_t* src, size_t srcSize) {
    if (!IsYaz0(src, srcSize)) {
        throw std::runtime_error("DecompressYaz0: Invalid Yaz0 signature");
    }
    uint32_t decompSize = (static_cast<uint32_t>(src[4]) << 24) |
                          (static_cast<uint32_t>(src[5]) << 16) |
                          (static_cast<uint32_t>(src[6]) << 8)  |
                          static_cast<uint32_t>(src[7]);
    if (decompSize > 128 * 1024 * 1024) {
        throw std::runtime_error("DecompressYaz0: Decompressed size exceeds limit");
    }

    std::vector<uint8_t> dst(decompSize);
    size_t srcPos = 16;
    size_t dstPos = 0;
    uint32_t validBits = 0;
    uint8_t currCodeByte = 0;

    while (dstPos < decompSize && srcPos < srcSize) {
        if (validBits == 0) {
            currCodeByte = src[srcPos++];
            validBits = 8;
        }

        if (currCodeByte & 0x80) {
            if (srcPos >= srcSize) break;
            dst[dstPos++] = src[srcPos++];
        } else {
            if (srcPos + 1 >= srcSize) break;
            uint8_t b1 = src[srcPos++];
            uint8_t b2 = src[srcPos++];
            uint32_t dist = (static_cast<uint32_t>(b1 & 0x0F) << 8) | static_cast<uint32_t>(b2);
            uint32_t numBytes = (b1 >> 4);

            if (numBytes == 0) {
                if (srcPos >= srcSize) break;
                numBytes = src[srcPos++] + 0x12;
            } else {
                numBytes += 2;
            }

            if (dist + 1 > dstPos) {
                throw std::runtime_error("DecompressYaz0: Backref distance exceeds current output offset");
            }

            size_t copySrc = dstPos - (dist + 1);
            for (uint32_t i = 0; i < numBytes && dstPos < decompSize; ++i) {
                dst[dstPos++] = dst[copySrc + i];
            }
        }

        currCodeByte <<= 1;
        --validBits;
    }

    return dst;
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

static std::shared_ptr<esfa::interface::ParsedAsset> ParseU8Internal(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& ctx,
    std::shared_ptr<gcesfa::formats::RarcArchive> rarc)
{
    rarc->isU8 = true;
    reader.Seek(0, esfa::stream::SeekOffsetType::Start);

    reader.ReadUInt32(); // 0x55AA382D
    rarc->u8RootNodeOffset = reader.ReadUInt32();
    rarc->u8HeaderSize = reader.ReadUInt32();
    rarc->u8DataOffset = reader.ReadUInt32();
    for (int i = 0; i < 16; ++i) {
        rarc->u8Reserved[i] = reader.ReadUByte();
    }

    if (rarc->u8RootNodeOffset + 12 > meta.size) {
        return rarc;
    }

    // Read Root Node to get totalNodes
    reader.Seek(rarc->u8RootNodeOffset, esfa::stream::SeekOffsetType::Start);
    uint32_t rootFlagsAndName = reader.ReadUInt32();
    uint32_t rootParentIndex = reader.ReadUInt32();
    uint32_t totalNodes = reader.ReadUInt32();

    if (totalNodes == 0 || totalNodes > 100000) {
        return rarc;
    }

    rarc->u8Nodes.resize(totalNodes);
    auto& rootNode = rarc->u8Nodes[0];
    rootNode.type = static_cast<uint8_t>((rootFlagsAndName >> 24) & 0xFF);
    rootNode.nameOffset = rootFlagsAndName & 0x00FFFFFF;
    rootNode.dataOffset = rootParentIndex;
    rootNode.size = totalNodes;

    // Read remaining nodes
    for (uint32_t i = 1; i < totalNodes; ++i) {
        auto& node = rarc->u8Nodes[i];
        uint32_t flagsAndName = reader.ReadUInt32();
        node.type = static_cast<uint8_t>((flagsAndName >> 24) & 0xFF);
        node.nameOffset = flagsAndName & 0x00FFFFFF;
        node.dataOffset = reader.ReadUInt32();
        node.size = reader.ReadUInt32();
    }

    // Read String Table
    uint32_t stringTableOffset = rarc->u8RootNodeOffset + totalNodes * 12;
    uint32_t stringTableSize = (rarc->u8HeaderSize > totalNodes * 12) ? (rarc->u8HeaderSize - (totalNodes * 12)) : 0;
    std::vector<uint8_t> stringTable(stringTableSize);
    if (stringTableSize > 0 && stringTableOffset + stringTableSize <= meta.size) {
        reader.Seek(stringTableOffset, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(stringTable.data()), static_cast<int32_t>(stringTableSize));
    }

    auto getString = [&](uint32_t offset) -> std::string {
        if (offset >= stringTable.size()) return "";
        const char* str = reinterpret_cast<const char*>(stringTable.data() + offset);
        return std::string(str);
    };

    for (auto& node : rarc->u8Nodes) {
        node.name = getString(node.nameOffset);
    }

    // Read File Payloads
    for (auto& node : rarc->u8Nodes) {
        if (node.type == 0 && node.size > 0) {
            if (node.dataOffset + node.size <= meta.size) {
                reader.Seek(node.dataOffset, esfa::stream::SeekOffsetType::Start);
                node.data.resize(node.size);
                reader.Read(reinterpret_cast<char*>(node.data.data()), static_cast<int32_t>(node.size));
            }
        }
    }


    // Delegate nested format swaps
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
        for (auto& node : rarc->u8Nodes) {
            if (node.type != 0 || node.data.empty()) {
                continue;
            }

            if (IsYaz0(node.data.data(), node.data.size())) {
                try {
                    node.data = DecompressYaz0(node.data.data(), node.data.size());
                    node.size = static_cast<uint32_t>(node.data.size());
                } catch (const std::exception& e) {
                    gcesfa::log(
                        gcesfa::LogLevel::Warning,
                        "[GCESFA] Failed to decompress inner Yaz0 U8 asset '%s': %s",
                        node.name.c_str(), e.what());
                }
            }

            std::string ext = GetExtension(node.name);
            if (ext == "arc" || ext == "rarc" || ext == "szs") {
                if (node.data.size() >= 4) {
                    bool isRarc = (node.data[0] == 'R' && node.data[1] == 'A' &&
                                   node.data[2] == 'R' && node.data[3] == 'C');
                    bool isU8 = (node.data[0] == 0x55 && node.data[1] == 0xAA &&
                                 node.data[2] == 0x38 && node.data[3] == 0x2D);
                    bool isYaz0 = (node.data[0] == 'Y' && node.data[1] == 'a' &&
                                   node.data[2] == 'z' && node.data[3] == '0');
                    if (!isRarc && !isU8 && !isYaz0) {
                        ext = "";
                    }
                } else {
                    ext = "";
                }
            } else if (ext.empty() || !registry->ContainsReader(ext)) {
                if (node.data.size() >= 4) {
                    if (node.data[0] == 'R' && node.data[1] == 'A' &&
                        node.data[2] == 'R' && node.data[3] == 'C')
                    {
                        ext = "arc";
                    } else if (node.data[0] == 0x55 && node.data[1] == 0xAA &&
                               node.data[2] == 0x38 && node.data[3] == 0x2D)
                    {
                        ext = "arc";
                    } else if (node.data[0] == 'Y' && node.data[1] == 'a' &&
                               node.data[2] == 'z' && node.data[3] == '0')
                    {
                        ext = "arc";
                    }
                }
            }

            if (!ext.empty() && registry->ContainsReader(ext) && registry->ContainsWriter(ext)) {
                try {
                    gcesfa::log(
                        gcesfa::LogLevel::Debug,
                        "[GCESFA] U8 swapping nested asset '%s' (%s)",
                        node.name.c_str(), ext.c_str());

                    auto inStream = std::make_shared<esfa::stream::MemoryStream>(node.data);
                    esfa::binary::Reader innerReader(inStream);
                    innerReader.SetEndianness(reader.GetEndianness());

                    esfa::interface::AssetMeta innerMeta;
                    innerMeta.name = ext;
                    innerMeta.offset = 0;
                    innerMeta.size = static_cast<uint32_t>(node.data.size());
                    innerMeta.sourceFile = meta.sourceFile / node.name;

                    std::any innerCtx = ctx;
                    auto innerParsed = registry->Parse(ext, innerReader, innerMeta, innerCtx);

                    auto outStream = std::make_shared<esfa::stream::MemoryStream>();
                    esfa::binary::Writer innerWriter(outStream);
                    innerWriter.SetEndianness(esfa::bit::Endianness::Native);

                    registry->Export(ext, innerWriter, innerParsed, innerCtx);
                    innerWriter.Close();

                    node.data = outStream->GetBuffer();
                    node.size = static_cast<uint32_t>(node.data.size());

                    gcesfa::log(
                        gcesfa::LogLevel::Debug,
                        "[GCESFA] U8 nested asset '%s' (%s) swapped -> %zu bytes",
                        node.name.c_str(), ext.c_str(), node.data.size());
                } catch (const std::exception& e) {
                    gcesfa::log(
                        gcesfa::LogLevel::Warning,
                        "[GCESFA] Failed to swap nested asset '%s' in '%s': %s",
                        node.name.c_str(), meta.sourceFile.string().c_str(), e.what());
                }
            }
        }
    }

    gcesfa::log(
        gcesfa::LogLevel::Debug,
        "[GCESFA] U8 successfully parsed '%s' (%zu nodes)",
        meta.sourceFile.string().c_str(), rarc->u8Nodes.size());

    return rarc;
}

static std::shared_ptr<esfa::interface::ParsedAsset> ParseRarcInternal(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& ctx)
{
    auto rarc = std::make_shared<gcesfa::formats::RarcArchive>();

    // 1. Read SArcHeader (0x20 bytes)
    reader.SetEndianness(esfa::bit::Endianness::Big);
    rarc->signature        = reader.ReadUInt32();

    if (rarc->signature == 0x43524152) { // 'RARC' in Little-Endian
        reader.SetEndianness(esfa::bit::Endianness::Native);
        rarc->signature = 0x52415243;
    } else if (rarc->signature == 0x2D38AA55) { // 'U.8-' in Little-Endian
        reader.SetEndianness(esfa::bit::Endianness::Native);
        rarc->signature = 0x55AA382D;
    }

    if (rarc->signature == 0x55AA382D) { // 'U.8-'
        return ParseU8Internal(reader, meta, ctx, rarc);
    }

    rarc->fileLength       = reader.ReadUInt32();
    rarc->headerLength     = reader.ReadUInt32();
    if (rarc->headerLength == 0x20000000) {
        // Detected Little-Endian RARC container
        reader.SetEndianness(esfa::bit::Endianness::Native);
        auto swap32 = [](uint32_t v) -> uint32_t {
            return ((v & 0xFF) << 24) | ((v & 0xFF00) << 8) | ((v & 0xFF0000) >> 8) | ((v >> 24) & 0xFF);
        };
        rarc->fileLength = swap32(rarc->fileLength);
        rarc->headerLength = 0x20;
    }
    rarc->fileDataOffset   = reader.ReadUInt32();
    rarc->fileDataLength   = reader.ReadUInt32();
    rarc->mramSize         = reader.ReadUInt32();
    rarc->aramSize         = reader.ReadUInt32();
    rarc->dvdSize          = reader.ReadUInt32();

    if (rarc->signature != 0x52415243) { // 'RARC'
        gcesfa::log(
            gcesfa::LogLevel::Debug,
            "[GCESFA] Non-RARC signature 0x%08X in '%s' (treating as raw passthrough)",
            rarc->signature, meta.sourceFile.string().c_str());
        rarc->rawPassthrough.resize(meta.size);
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(rarc->rawPassthrough.data()), static_cast<int32_t>(meta.size));
        return rarc;
    }

    // 2. Read SArcDataInfo (0x20 bytes) at headerLength
    reader.Seek(rarc->headerLength, esfa::stream::SeekOffsetType::Start);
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
    reader.Seek(absNodeOffset, esfa::stream::SeekOffsetType::Start);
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
    reader.Seek(absFileEntryOffset, esfa::stream::SeekOffsetType::Start);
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
    reader.Seek(absStringTableOffset, esfa::stream::SeekOffsetType::Start);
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
        bool isMram = (entry.typeFlags & 0x01) != 0;
        if (isDirectory || !isMram || entry.dataSize == 0) {
            continue;
        }

        const uint32_t fileAbsOffset = absFileDataBase + entry.dataOffset;
        if (meta.size > 0 && fileAbsOffset + entry.dataSize > meta.size) {
            gcesfa::log(
                gcesfa::LogLevel::Warning,
                "[GCESFA] File entry '%s' offset %u size %u exceeds archive size %u",
                entry.name.c_str(), fileAbsOffset, entry.dataSize, meta.size);
            continue;
        }
        reader.Seek(fileAbsOffset, esfa::stream::SeekOffsetType::Start);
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

    if (registry) {
        for (auto& entry : rarc->fileEntries) {
            bool isDirectory = (entry.typeFlags & 0x02) != 0;
            if (isDirectory || entry.data.empty()) {
                continue;
            }

            if (IsYaz0(entry.data.data(), entry.data.size())) {
                try {
                    entry.data = DecompressYaz0(entry.data.data(), entry.data.size());
                    entry.typeFlags &= ~0x80;
                    entry.dataSize = static_cast<uint32_t>(entry.data.size());
                } catch (const std::exception& e) {
                    gcesfa::log(
                        gcesfa::LogLevel::Warning,
                        "[GCESFA] Failed to decompress inner Yaz0 asset '%s': %s",
                        entry.name.c_str(), e.what());
                }
            }

            std::string ext = GetExtension(entry.name);
            if (ext == "arc" || ext == "rarc" || ext == "szs") {
                // Only treat as nested RARC if it starts with 'RARC' or 'Yaz0'
                if (entry.data.size() >= 4) {
                    bool isRarc = (entry.data[0] == 'R' && entry.data[1] == 'A' &&
                                   entry.data[2] == 'R' && entry.data[3] == 'C');
                    bool isYaz0 = (entry.data[0] == 'Y' && entry.data[1] == 'a' &&
                                   entry.data[2] == 'z' && entry.data[3] == '0');
                    if (!isRarc && !isYaz0) {
                        ext = "";
                    }
                } else {
                    ext = "";
                }
            } else if (ext.empty() || !registry->ContainsReader(ext)) {
                // Check for embedded RARC magic ('RARC') or 'Yaz0'
                if (entry.data.size() >= 4) {
                    if (entry.data[0] == 'R' && entry.data[1] == 'A' &&
                        entry.data[2] == 'R' && entry.data[3] == 'C')
                    {
                        ext = "arc";
                    } else if (entry.data[0] == 'Y' && entry.data[1] == 'a' &&
                               entry.data[2] == 'z' && entry.data[3] == '0')
                    {
                        ext = "arc";
                    }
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
                    esfa::bit::Endianness innerEndianness = reader.GetEndianness();
                    if (innerEndianness == esfa::bit::Endianness::Native) {
                        innerEndianness = esfa::bit::Endianness::Big;
                    }
                    innerReader.SetEndianness(innerEndianness);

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

                    gcesfa::log(
                        gcesfa::LogLevel::Debug,
                        "[GCESFA] RARC nested asset '%s' (%s) swapped -> %zu bytes",
                        entry.name.c_str(), ext.c_str(), entry.data.size());
                } catch (const std::exception& e) {
                    gcesfa::log(
                        gcesfa::LogLevel::Warning,
                        "[GCESFA] Failed to swap nested asset '%s' in '%s': %s",
                        entry.name.c_str(), meta.sourceFile.string().c_str(), e.what());
                }
            }
        }
    }

    gcesfa::log(
        gcesfa::LogLevel::Debug,
        "[GCESFA] RARC successfully parsed '%s' (%zu entries)",
        meta.sourceFile.string().c_str(), rarc->fileEntries.size());

    return rarc;
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseRarc(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& ctx)
{
    uint32_t magic = reader.ReadUInt32();
    reader.Seek(0, esfa::stream::SeekOffsetType::Start);

    if (magic == 0x59617A30) { // 'Yaz0'
        uint32_t totalSize = meta.size;
        std::vector<uint8_t> compressed(totalSize);
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(compressed.data()), static_cast<int32_t>(totalSize));

        std::vector<uint8_t> decompressed = DecompressYaz0(compressed.data(), compressed.size());
        auto memStream = std::make_shared<esfa::stream::MemoryStream>(decompressed);
        esfa::binary::Reader decompReader(memStream);
        decompReader.SetEndianness(reader.GetEndianness());

        esfa::interface::AssetMeta decompMeta = meta;
        decompMeta.size = static_cast<uint32_t>(decompressed.size());
        return ParseRarcInternal(decompReader, decompMeta, ctx);
    }

    return ParseRarcInternal(reader, meta, ctx);
}

static void ExportU8Internal(
    esfa::binary::Writer& writer,
    std::shared_ptr<gcesfa::formats::RarcArchive> rarc)
{
    writer.SetEndianness(esfa::bit::Endianness::Big);

    // 1. Build string table
    std::vector<uint8_t> stringTable;
    stringTable.push_back(0); // Root directory string is "" at offset 0

    for (size_t i = 1; i < rarc->u8Nodes.size(); ++i) {
        auto& node = rarc->u8Nodes[i];
        node.nameOffset = static_cast<uint32_t>(stringTable.size());
        for (char c : node.name) {
            stringTable.push_back(static_cast<uint8_t>(c));
        }
        stringTable.push_back(0);
    }

    const uint32_t totalNodes = static_cast<uint32_t>(rarc->u8Nodes.size());
    const uint32_t rootNodeOffset = 0x20;
    const uint32_t nodeTableSize = totalNodes * 12;
    const uint32_t stringTableSize = static_cast<uint32_t>(stringTable.size());
    const uint32_t headerSize = nodeTableSize + stringTableSize;
    const uint32_t unalignedDataOffset = rootNodeOffset + headerSize;
    const uint32_t dataOffset = static_cast<uint32_t>(Align32(unalignedDataOffset));

    // 2. Calculate file offsets with 32-byte alignment
    uint32_t currentDataOffset = dataOffset;
    for (auto& node : rarc->u8Nodes) {
        if (node.type == 0) { // file
            if (!node.data.empty()) {
                currentDataOffset = static_cast<uint32_t>(Align32(currentDataOffset));
                node.dataOffset = currentDataOffset;
                node.size = static_cast<uint32_t>(node.data.size());
                currentDataOffset += node.size;
            } else {
                node.dataOffset = currentDataOffset;
                node.size = 0;
            }
        }
    }

    // 3. Write U8 Header (0x20 bytes)
    writer.Write(static_cast<uint32_t>(0x55AA382D)); // 'U.8-'
    writer.Write(rootNodeOffset);
    writer.Write(headerSize);
    writer.Write(dataOffset);
    for (int i = 0; i < 16; ++i) {
        writer.Write(rarc->u8Reserved[i]);
    }

    // 4. Write Node Table
    for (size_t i = 0; i < rarc->u8Nodes.size(); ++i) {
        const auto& node = rarc->u8Nodes[i];
        uint32_t flagsAndName = (static_cast<uint32_t>(node.type) << 24) |
                                (node.nameOffset & 0x00FFFFFF);
        writer.Write(flagsAndName);
        writer.Write(node.dataOffset);
        writer.Write(node.size);
    }

    // 5. Write String Table
    if (!stringTable.empty()) {
        writer.Write(reinterpret_cast<char*>(stringTable.data()), stringTable.size());
    }

    // 6. Pad to Data Offset
    uint32_t currentPos = rootNodeOffset + headerSize;
    if (dataOffset > currentPos) {
        std::vector<char> pad(dataOffset - currentPos, 0);
        writer.Write(pad.data(), pad.size());
    }

    // 7. Write File Data Payloads
    uint32_t dataWritten = dataOffset;
    for (const auto& node : rarc->u8Nodes) {
        if (node.type == 0 && !node.data.empty()) {
            if (node.dataOffset > dataWritten) {
                std::vector<char> pad(node.dataOffset - dataWritten, 0);
                writer.Write(pad.data(), pad.size());
                dataWritten = node.dataOffset;
            }
            writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(node.data.data())), node.data.size());
            dataWritten += static_cast<uint32_t>(node.data.size());
        }
    }

    // Pad end of file to 32 bytes
    uint32_t alignedTotal = static_cast<uint32_t>(Align32(dataWritten));
    if (alignedTotal > dataWritten) {
        std::vector<char> pad(alignedTotal - dataWritten, 0);
        writer.Write(pad.data(), pad.size());
    }

    gcesfa::log(
        gcesfa::LogLevel::Debug,
        "[GCESFA] U8 successfully exported %zu nodes (total %u bytes)",
        rarc->u8Nodes.size(), alignedTotal);
}

void ExportRarc(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto rarc = std::static_pointer_cast<gcesfa::formats::RarcArchive>(asset);

    // Archive container metadata in Big-Endian
    writer.SetEndianness(esfa::bit::Endianness::Big);

    if (rarc->isU8) {
        ExportU8Internal(writer, rarc);
        return;
    }

    if (!rarc->rawPassthrough.empty()) {
        writer.Write(reinterpret_cast<char*>(rarc->rawPassthrough.data()), rarc->rawPassthrough.size());
        return;
    }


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
        bool isMram = (entry.typeFlags & 0x01) != 0;
        if (isDirectory || !isMram) {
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

    // Pad from end of string table to fileDataOffset
    if (fileDataOffset > unalignedDataOffset) {
        std::vector<char> pad(fileDataOffset - unalignedDataOffset, 0);
        writer.Write(pad.data(), pad.size());
    }

    // 8. Write File Payloads (with 32-byte alignment padding)
    uint32_t currentWrittenOffset = 0;
    for (const auto& entry : rarc->fileEntries) {
        bool isDirectory = (entry.typeFlags & 0x02) != 0;
        bool isMram = (entry.typeFlags & 0x01) != 0;
        if (isDirectory || !isMram || entry.data.empty()) {
            continue;
        }

        uint32_t alignedOffset = static_cast<uint32_t>(Align32(currentWrittenOffset));
        if (alignedOffset > currentWrittenOffset) {
            std::vector<char> pad(alignedOffset - currentWrittenOffset, 0);
            writer.Write(pad.data(), pad.size());
        }

        writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(entry.data.data())),
                     entry.data.size());
        currentWrittenOffset = alignedOffset + static_cast<uint32_t>(entry.data.size());
    }

    // Pad file data block to total fileDataLength
    if (fileDataLength > currentWrittenOffset) {
        std::vector<char> pad(fileDataLength - currentWrittenOffset, 0);
        writer.Write(pad.data(), pad.size());
    }

    gcesfa::log(
        gcesfa::LogLevel::Debug,
        "[GCESFA] RARC successfully exported %zu entries (total %u bytes)",
        rarc->fileEntries.size(), totalFileLength);
}

} // anonymous namespace

void gcesfa::formats::RegisterRarc(esfa::interface::Registry& registry)
{
    registry.RegisterReader("arc", ParseRarc);
    registry.RegisterWriter("arc", ExportRarc);
    registry.RegisterReader("rarc", ParseRarc);
    registry.RegisterWriter("rarc", ExportRarc);
    registry.RegisterReader("szs", ParseRarc);
    registry.RegisterWriter("szs", ExportRarc);
}
