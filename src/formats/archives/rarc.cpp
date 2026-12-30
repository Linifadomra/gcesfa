/**
 * @file rarc.cpp
 *
 * Reader/writer for the Nintendo RARC (.arc) archive format.
 * Delegates inner asset swapping to formats registered in the ESFA registry.
 * Uses mmap + spans for zero-copy file entry parsing and streaming export.
 */

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>

#include "gcesfa/formats/archives/rarc.hpp"
#include "gcesfa/formats/scene/bcsv.hpp"
#include "gcesfa/compression/yaz0.hpp"
#include "gcesfa/utils/writer_utils.hpp"
#include "gcesfa/utils/error_utils.hpp"
#include "gcesfa/utils/mmap.hpp"
#include "gcesfa/context.hpp"
#include "gcesfa/logger.hpp"

#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/stream/memory_view_stream.hpp"

namespace {

using gcesfa::utils::Align32;
using gcesfa::compression::IsYaz0;
using gcesfa::compression::DecompressYaz0;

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
    std::shared_ptr<gcesfa::formats::RarcArchive> rarc,
    std::span<const uint8_t> baseSpan)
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

    // Assign File Payload Spans (zero-copy)
    for (auto& node : rarc->u8Nodes) {
        if (node.type == 0 && node.size > 0) {
            if (node.dataOffset + node.size <= baseSpan.size()) {
                node.SetView(baseSpan.subspan(node.dataOffset, node.size));
            }
        }
    }

    // Delegate nested format swaps
    esfa::interface::Registry* registry = nullptr;
    try {
        registry = &gcesfa::GetRegistry(ctx);
    } catch (...) {
        registry = nullptr;
    }

    if (registry && reader.GetEndianness() != esfa::bit::Endianness::Native) {
        for (auto& node : rarc->u8Nodes) {
            if (node.type != 0 || node.data.empty()) {
                continue;
            }

            if (IsYaz0(node.data.data(), node.data.size())) {
                try {
                    std::vector<uint8_t> decomp = DecompressYaz0(node.data.data(), node.data.size());
                    node.SetOwned(std::move(decomp));
                    node.size = static_cast<uint32_t>(node.data.size());
                } catch (const std::exception& e) {
                    std::string fourcc = gcesfa::utils::FormatFourCCFromBytes(node.data.data(), node.data.size());
                    gcesfa::log(
                        gcesfa::LogLevel::Warning,
                        "[GCESFA] Failed to decompress inner Yaz0 U8 asset (format: 'yaz0', path: '%s', offset: 0x%X (%u), FourCC: %s): %s",
                        (meta.sourceFile / gcesfa::utils::EscapeName(node.name)).string().c_str(),
                        node.dataOffset, node.dataOffset,
                        fourcc.c_str(),
                        e.what());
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
            } else if (ext == "plc") {
                if (node.data.size() < 8 || node.data[0] != 'S' || node.data[1] != 'P' ||
                    node.data[2] != 'L' || node.data[3] != 'C') {
                    ext = "";
                }
            } else if (ext == "blo") {
                if (node.data.size() < 8 || node.data[0] != 'S' || node.data[1] != 'C' ||
                    node.data[2] != 'R' || node.data[3] != 'N') {
                    ext = "";
                }
            } else if (ext == "bmg") {
                if (node.data.size() < 8 || node.data[0] != 'M' || node.data[1] != 'E' ||
                    node.data[2] != 'S' || node.data[3] != 'G') {
                    ext = "";
                }
            } else if (ext == "bfn") {
                if (node.data.size() < 8 || node.data[0] != 'F' || node.data[1] != 'O' ||
                    node.data[2] != 'N' || node.data[3] != 'T') {
                    ext = "";
                }
            } else if (ext == "jpc") {
                if (node.data.size() < 8 || node.data[0] != 'J' || node.data[1] != 'P' ||
                    node.data[2] != 'A' || node.data[3] != 'C') {
                    ext = "";
                }
            } else if (ext == "bmd" || ext == "bdl" || ext == "bck" || ext == "btk" || ext == "brk" ||
                       ext == "bpk" || ext == "btp" || ext == "bca" || ext == "bva" || ext == "blk" || ext == "bls") {
                if (node.data.size() < 32) {
                    ext = "";
                } else {
                    bool isJ3D = (node.data[0] == 'J' && node.data[1] == '3' && node.data[2] == 'D' &&
                                  (node.data[3] == '1' || node.data[3] == '2')) ||
                                 ((node.data[0] == '1' || node.data[0] == '2') && node.data[1] == 'D' &&
                                  node.data[2] == '3' && node.data[3] == 'J');
                    if (!isJ3D) {
                        ext = "";
                    }
                }
            } else if (ext == "baa") {
                if (node.data.size() < 8 || node.data[0] != 'A' || node.data[1] != 'A' ||
                    node.data[2] != '_' || node.data[3] != '<') {
                    ext = "";
                }
            } else if (ext == "bti") {
                if (node.data.size() < 32) {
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
                    } else if (node.data.size() >= 8 && node.data[0] == 'J' &&
                               node.data[1] == '3' && node.data[2] == 'D')
                    {
                        const std::string magic(
                            reinterpret_cast<const char*>(node.data.data()) + 4, 4);
                        if (magic == "bmd3" || magic == "bdl4" || magic == "bdl3") {
                            ext = "bmd";
                        } else if (magic == "btk1") {
                            ext = "btk";
                        } else if (magic == "bck1") {
                            ext = "bck";
                        } else if (magic == "brk1") {
                            ext = "brk";
                        } else if (magic == "bpk1") {
                            ext = "bpk";
                        } else if (magic == "btp1") {
                            ext = "btp";
                        } else if (magic == "bca1") {
                            ext = "bca";
                        } else if (magic == "bva1") {
                            ext = "bva";
                        }
                    } else if (node.data[0] == 'R' && node.data[1] == 'L' &&
                               node.data[2] == 'Y' && node.data[3] == 'T')
                    {
                        ext = "rlyt";
                    } else if (node.data[0] == 'R' && node.data[1] == 'L' &&
                               node.data[2] == 'A' && node.data[3] == 'N')
                    {
                        ext = "rlan";
                    } else if (node.data[0] == 0x00 && node.data[1] == 0x20 &&
                               node.data[2] == 0xAF && node.data[3] == 0x30)
                    {
                        ext = "tpl";
                    } else if (gcesfa::formats::LooksLikeBcsv(node.data.data(), node.data.size())) {
                        ext = "bcsv";
                    }
                }
            }

            if (!ext.empty() && registry->ContainsReader(ext) && registry->ContainsWriter(ext)) {
                try {
                    gcesfa::log(
                        gcesfa::LogLevel::Debug,
                        "[GCESFA] U8 swapping nested asset '%s' (%s)",
                        node.name.c_str(), ext.c_str());

                    auto inStream = std::make_shared<esfa::stream::MemoryViewStream>(node.data);
                    esfa::binary::Reader innerReader(inStream);
                    innerReader.SetEndianness(reader.GetEndianness());

                    esfa::interface::AssetMeta innerMeta;
                    innerMeta.name = ext;
                    innerMeta.offset = 0;
                    innerMeta.size = static_cast<uint32_t>(node.data.size());
                    innerMeta.sourceFile = meta.sourceFile / gcesfa::utils::EscapeName(node.name);

                    std::any innerCtx = ctx;
                    auto innerParsed = registry->Parse(ext, innerReader, innerMeta, innerCtx);

                    auto outStream = std::make_shared<esfa::stream::MemoryStream>();
                    esfa::binary::Writer innerWriter(outStream);
                    innerWriter.SetEndianness(esfa::bit::Endianness::Native);

                    registry->Export(ext, innerWriter, innerParsed, innerCtx);
                    innerWriter.Close();

                    node.SetOwned(outStream->GetBuffer());
                    node.size = static_cast<uint32_t>(node.data.size());

                    gcesfa::log(
                        gcesfa::LogLevel::Debug,
                        "[GCESFA] U8 nested asset '%s' (%s) swapped -> %zu bytes",
                        node.name.c_str(), ext.c_str(), node.data.size());
                } catch (const std::exception& e) {
                    std::string fourcc = gcesfa::utils::FormatFourCCFromBytes(node.data.data(), node.data.size());
                    gcesfa::log(
                        gcesfa::LogLevel::Warning,
                        "[GCESFA] Failed to swap nested asset (format: '%s', path: '%s', offset: 0x%X (%u), FourCC: %s): %s",
                        ext.c_str(),
                        (meta.sourceFile / gcesfa::utils::EscapeName(node.name)).string().c_str(),
                        node.dataOffset, node.dataOffset,
                        fourcc.c_str(),
                        e.what());
                }
            } else {
                gcesfa::log(gcesfa::LogLevel::Debug, "Unknown nested file: %s\n", node.name.c_str());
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
    std::any& ctx,
    std::shared_ptr<gcesfa::formats::RarcArchive> rarc,
    std::span<const uint8_t> baseSpan)
{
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
        return ParseU8Internal(reader, meta, ctx, rarc, baseSpan);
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
        rarc->rawPassthrough = baseSpan;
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

    // 6. Assign File Payload Spans (zero-copy)
    const uint32_t absFileDataBase = rarc->headerLength + rarc->fileDataOffset;

    for (auto& entry : rarc->fileEntries) {
        bool isDirectory = (entry.typeFlags & 0x02) != 0;
        bool isMram = (entry.typeFlags & 0x01) != 0;
        if (isDirectory || !isMram || entry.dataSize == 0) {
            continue;
        }

        const uint32_t fileAbsOffset = absFileDataBase + entry.dataOffset;
        if (fileAbsOffset + entry.dataSize <= baseSpan.size()) {
            entry.SetView(baseSpan.subspan(fileAbsOffset, entry.dataSize));
        } else {
            gcesfa::log(
                gcesfa::LogLevel::Warning,
                "[GCESFA] File entry '%s' offset %u size %u exceeds archive size %zu",
                entry.name.c_str(), fileAbsOffset, entry.dataSize, baseSpan.size());
        }
    }

    // 7. Delegate nested format swaps via ESFA Registry
    esfa::interface::Registry* registry = nullptr;
    try {
        registry = &gcesfa::GetRegistry(ctx);
    } catch (...) {
        registry = nullptr;
    }

    if (registry && reader.GetEndianness() != esfa::bit::Endianness::Native) {
        for (auto& entry : rarc->fileEntries) {
            bool isDirectory = (entry.typeFlags & 0x02) != 0;
            if (isDirectory || entry.data.empty()) {
                continue;
            }

            if (IsYaz0(entry.data.data(), entry.data.size())) {
                try {
                    std::vector<uint8_t> decomp = DecompressYaz0(entry.data.data(), entry.data.size());
                    entry.SetOwned(std::move(decomp));
                    entry.typeFlags &= ~0x84;
                    entry.dataSize = static_cast<uint32_t>(entry.data.size());
                } catch (const std::exception& e) {
                    const uint32_t fileAbsOffset = absFileDataBase + entry.dataOffset;
                    std::string fourcc = gcesfa::utils::FormatFourCCFromBytes(entry.data.data(), entry.data.size());
                    gcesfa::log(
                        gcesfa::LogLevel::Warning,
                        "[GCESFA] Failed to decompress inner Yaz0 asset (format: 'yaz0', path: '%s', offset: 0x%X (%u), FourCC: %s): %s",
                        (meta.sourceFile / gcesfa::utils::EscapeName(entry.name)).string().c_str(),
                        fileAbsOffset, fileAbsOffset,
                        fourcc.c_str(),
                        e.what());
                }
            }

            std::string ext = GetExtension(entry.name);
            if (ext == "arc" || ext == "rarc" || ext == "szs") {
                // Only treat as nested RARC if it starts with 'RARC' or 'Yaz0'
                if (entry.data.size() >= 4) {
                    bool isRarc = (entry.data[0] == 'R' && entry.data[1] == 'A' &&
                                   entry.data[2] == 'R' && entry.data[3] == 'C');
                    bool isYaz0 = (entry.data[0] == 'Y' && IsYaz0(entry.data.data(), entry.data.size()));
                    if (!isRarc && !isYaz0) {
                        ext = "";
                    }
                } else {
                    ext = "";
                }
            } else if (ext == "plc") {
                if (entry.data.size() < 8 || entry.data[0] != 'S' || entry.data[1] != 'P' ||
                    entry.data[2] != 'L' || entry.data[3] != 'C') {
                    ext = "";
                }
            } else if (ext == "blo") {
                if (entry.data.size() < 8 || entry.data[0] != 'S' || entry.data[1] != 'C' ||
                    entry.data[2] != 'R' || entry.data[3] != 'N') {
                    ext = "";
                }
            } else if (ext == "bmg") {
                if (entry.data.size() < 8 || entry.data[0] != 'M' || entry.data[1] != 'E' ||
                    entry.data[2] != 'S' || entry.data[3] != 'G') {
                    ext = "";
                }
            } else if (ext == "bfn") {
                if (entry.data.size() < 8 || entry.data[0] != 'F' || entry.data[1] != 'O' ||
                    entry.data[2] != 'N' || entry.data[3] != 'T') {
                    ext = "";
                }
            } else if (ext == "jpc") {
                if (entry.data.size() < 8 || entry.data[0] != 'J' || entry.data[1] != 'P' ||
                    entry.data[2] != 'A' || entry.data[3] != 'C') {
                    ext = "";
                }
            } else if (ext == "bmd" || ext == "bdl" || ext == "bck" || ext == "btk" || ext == "brk" ||
                       ext == "bpk" || ext == "btp" || ext == "bca" || ext == "bva" || ext == "blk" || ext == "bls") {
                if (entry.data.size() < 32) {
                    ext = "";
                } else {
                    bool isJ3D = (entry.data[0] == 'J' && entry.data[1] == '3' && entry.data[2] == 'D' &&
                                  (entry.data[3] == '1' || entry.data[3] == '2')) ||
                                 ((entry.data[0] == '1' || entry.data[0] == '2') && entry.data[1] == 'D' &&
                                  entry.data[2] == '3' && entry.data[3] == 'J');
                    if (!isJ3D) {
                        ext = "";
                    }
                }
            } else if (ext == "baa") {
                if (entry.data.size() < 8 || entry.data[0] != 'A' || entry.data[1] != 'A' ||
                    entry.data[2] != '_' || entry.data[3] != '<') {
                    ext = "";
                }
            } else if (ext == "bti") {
                if (entry.data.size() < 32) {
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
                    } else if (entry.data.size() >= 8 && entry.data[0] == 'J' &&
                               entry.data[1] == '3' && entry.data[2] == 'D')
                    {
                        const std::string magic(
                            reinterpret_cast<const char*>(entry.data.data()) + 4, 4);
                        if (magic == "bmd3" || magic == "bdl4" || magic == "bdl3") {
                            ext = "bmd";
                        } else if (magic == "btk1") {
                            ext = "btk";
                        } else if (magic == "bck1") {
                            ext = "bck";
                        } else if (magic == "brk1") {
                            ext = "brk";
                        } else if (magic == "bpk1") {
                            ext = "bpk";
                        } else if (magic == "btp1") {
                            ext = "btp";
                        } else if (magic == "bca1") {
                            ext = "bca";
                        } else if (magic == "bva1") {
                            ext = "bva";
                        }
                    } else if (entry.data[0] == 'R' && entry.data[1] == 'L' &&
                               entry.data[2] == 'Y' && entry.data[3] == 'T')
                    {
                        ext = "rlyt";
                    } else if (entry.data[0] == 'R' && entry.data[1] == 'L' &&
                               entry.data[2] == 'A' && entry.data[3] == 'N')
                    {
                        ext = "rlan";
                    } else if (entry.data[0] == 0x00 && entry.data[1] == 0x20 &&
                               entry.data[2] == 0xAF && entry.data[3] == 0x30)
                    {
                        ext = "tpl";
                    } else if (gcesfa::formats::LooksLikeBcsv(entry.data.data(), entry.data.size())) {
                        ext = "bcsv";
                    }
                }
            }
            if (!ext.empty() && registry->ContainsReader(ext) && registry->ContainsWriter(ext)) {
                try {
                    gcesfa::log(
                        gcesfa::LogLevel::Debug,
                        "[GCESFA] RARC swapping nested asset '%s' (%s)",
                        entry.name.c_str(), ext.c_str());

                    // Parse nested asset directly from span view (zero copy input stream)
                    auto inStream = std::make_shared<esfa::stream::MemoryViewStream>(entry.data);
                    esfa::binary::Reader innerReader(inStream);
                    esfa::bit::Endianness innerEndianness = reader.GetEndianness();
                    innerReader.SetEndianness(innerEndianness);

                    esfa::interface::AssetMeta innerMeta;
                    innerMeta.name = ext;
                    innerMeta.offset = 0;
                    innerMeta.size = static_cast<uint32_t>(entry.data.size());
                    innerMeta.sourceFile = meta.sourceFile / gcesfa::utils::EscapeName(entry.name);

                    std::any innerCtx = ctx;
                    auto innerParsed = registry->Parse(ext, innerReader, innerMeta, innerCtx);

                    // Export nested asset to memory in Native/Little Endian
                    auto outStream = std::make_shared<esfa::stream::MemoryStream>();
                    esfa::binary::Writer innerWriter(outStream);
                    innerWriter.SetEndianness(esfa::bit::Endianness::Native);

                    registry->Export(ext, innerWriter, innerParsed, innerCtx);
                    innerWriter.Close();

                    // Update payload buffer with owned swapped data
                    entry.SetOwned(outStream->GetBuffer());
                    entry.dataSize = static_cast<uint32_t>(entry.data.size());

                    gcesfa::log(
                        gcesfa::LogLevel::Debug,
                        "[GCESFA] RARC nested asset '%s' (%s) swapped -> %zu bytes",
                        entry.name.c_str(), ext.c_str(), entry.data.size());
                } catch (const std::exception& e) {
                    const uint32_t fileAbsOffset = absFileDataBase + entry.dataOffset;
                    std::string fourcc = gcesfa::utils::FormatFourCCFromBytes(entry.data.data(), entry.data.size());
                    gcesfa::log(
                        gcesfa::LogLevel::Warning,
                        "[GCESFA] Failed to swap nested asset (format: '%s', path: '%s', offset: 0x%X (%u), FourCC: %s): %s",
                        ext.c_str(),
                        (meta.sourceFile / gcesfa::utils::EscapeName(entry.name)).string().c_str(),
                        fileAbsOffset, fileAbsOffset,
                        fourcc.c_str(),
                        e.what());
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

} // anonymous namespace

namespace gcesfa::formats {

std::shared_ptr<esfa::interface::ParsedAsset> ParseRarc(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& ctx)
{
    auto rarc = std::make_shared<gcesfa::formats::RarcArchive>();
    std::span<const uint8_t> baseSpan;

    // 1. Try to memory map directly from source file on disk if it exists
    std::error_code ec;
    if (!meta.sourceFile.empty() && std::filesystem::is_regular_file(meta.sourceFile, ec) && meta.size > 0) {
        const std::uintmax_t fileSize = std::filesystem::file_size(meta.sourceFile, ec);
        if (!ec && static_cast<std::uintmax_t>(meta.offset) + meta.size == fileSize) {
            try {
                auto mapping = std::make_shared<gcesfa::utils::MemoryMapping>(
                    meta.sourceFile, meta.offset, meta.size);
                if (mapping->IsValid()) {
                    baseSpan = mapping->GetSpan();
                    rarc->mappedMemoryHolder = mapping;
                }
            } catch (...) {
                // Fall back to stream reading
            }
        }
    }

    // 2. If not mapped from disk, read stream into rarc->backingStorage
    if (baseSpan.empty()) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        uint32_t totalSize = meta.size;
        rarc->backingStorage.resize(totalSize);
        if (totalSize > 0) {
            reader.Read(reinterpret_cast<char*>(rarc->backingStorage.data()), static_cast<int32_t>(totalSize));
        }
        baseSpan = std::span<const uint8_t>(rarc->backingStorage.data(), rarc->backingStorage.size());
    }

    // 3. Decompress Yaz0 if applicable
    if (baseSpan.size() >= 4 && baseSpan[0] == 'Y' && baseSpan[1] == 'a' && baseSpan[2] == 'z' && baseSpan[3] == '0') {
        rarc->backingStorage = DecompressYaz0(baseSpan.data(), baseSpan.size());
        rarc->mappedMemoryHolder.reset(); // Spans now point into rarc->backingStorage
        baseSpan = std::span<const uint8_t>(rarc->backingStorage.data(), rarc->backingStorage.size());
    }

    // 4. Create zero-copy MemoryViewStream over baseSpan and parse
    auto viewStream = std::make_shared<esfa::stream::MemoryViewStream>(baseSpan);
    esfa::binary::Reader viewReader(viewStream);
    viewReader.SetEndianness(reader.GetEndianness());

    esfa::interface::AssetMeta subMeta = meta;
    subMeta.size = static_cast<uint32_t>(baseSpan.size());

    return ParseRarcInternal(viewReader, subMeta, ctx, rarc, baseSpan);
}

static void ExportU8Internal(
    esfa::binary::Writer& writer,
    std::shared_ptr<gcesfa::formats::RarcArchive> rarc)
{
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

    // 7. Write File Data Payloads directly from spans/memory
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

    if (rarc->isU8) {
        ExportU8Internal(writer, rarc);
        return;
    }

    if (!rarc->rawPassthrough.empty()) {
        writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(rarc->rawPassthrough.data())), rarc->rawPassthrough.size());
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

    // 8. Write File Payloads directly from spans/memory (with 32-byte alignment padding)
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

} // namespace gcesfa::formats

namespace {

uint32_t LoadBE32(const uint8_t* p)
{
    return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

uint32_t LoadHost32(const uint8_t* p)
{
    uint32_t value = 0;
    std::memcpy(&value, p, sizeof(value));
    return value;
}

uint32_t LoadU32(const uint8_t* data, bool dataIsBigEndian)
{
    return dataIsBigEndian ? LoadBE32(data) : LoadHost32(data);
}

void SwapAt32(uint8_t* data, size_t size, size_t offset)
{
    if (offset + sizeof(uint32_t) > size) {
        throw std::runtime_error("SwapRarcInPlace: 32 bit field out of bounds");
    }
    const uint32_t value = LoadBE32(data + offset);
    std::memcpy(data + offset, &value, sizeof(value));
}

void SwapAt16(uint8_t* data, size_t size, size_t offset)
{
    if (offset + sizeof(uint16_t) > size) {
        throw std::runtime_error("SwapRarcInPlace: 16 bit field out of bounds");
    }
    const uint16_t value = static_cast<uint16_t>((data[offset] << 8) | data[offset + 1]);
    std::memcpy(data + offset, &value, sizeof(value));
}

} // anonymous namespace

void gcesfa::formats::SwapRarcInPlace(uint8_t* data, size_t size, bool dataIsBigEndian)
{
    constexpr size_t kHeader = 0x20;
    constexpr size_t kInfo = 0x20;
    constexpr size_t kNodeStride = 0x10;
    constexpr size_t kFileStride = 0x14;

    if (size < kHeader + kInfo) {
        throw std::runtime_error("SwapRarcInPlace: buffer smaller than RARC header");
    }

    const uint32_t magic = LoadU32(data, dataIsBigEndian);

    if (dataIsBigEndian && magic == 0x43524152) {
        return;
    }

    if (dataIsBigEndian && magic != 0x52415243) {
        throw std::runtime_error("SwapRarcInPlace: bad magic, expected RARC");
    }

    const uint32_t headerLength = LoadU32(data + 0x08, dataIsBigEndian);

    if (headerLength + kInfo > size) {
        throw std::runtime_error("SwapRarcInPlace: info block out of bounds");
    }

    const uint8_t* info = data + headerLength;
    const uint32_t nodeCount = LoadU32(info + 0x00, dataIsBigEndian);
    const uint32_t nodeOffset = LoadU32(info + 0x04, dataIsBigEndian);
    const uint32_t fileCount = LoadU32(info + 0x08, dataIsBigEndian);
    const uint32_t fileOffset = LoadU32(info + 0x0C, dataIsBigEndian);

    const size_t nodeBase = headerLength + nodeOffset;
    const size_t fileBase = headerLength + fileOffset;

    if (nodeBase + static_cast<size_t>(nodeCount) * kNodeStride > size) {
        throw std::runtime_error("SwapRarcInPlace: node table out of bounds");
    }

    if (fileBase + static_cast<size_t>(fileCount) * kFileStride > size) {
        throw std::runtime_error("SwapRarcInPlace: file entry table out of bounds");
    }

    for (size_t offset = 0; offset < kHeader; offset += sizeof(uint32_t)) {
        SwapAt32(data, size, offset);
    }

    for (size_t offset = 0; offset < 0x18; offset += sizeof(uint32_t)) {
        SwapAt32(data, size, headerLength + offset);
    }

    SwapAt16(data, size, headerLength + 0x18);

    for (uint32_t i = 0; i < nodeCount; ++i) {
        const size_t node = nodeBase + static_cast<size_t>(i) * kNodeStride;
        SwapAt32(data, size, node + 0x00);
        SwapAt32(data, size, node + 0x04);
        SwapAt16(data, size, node + 0x08);
        SwapAt16(data, size, node + 0x0A);
        SwapAt32(data, size, node + 0x0C);
    }

    for (uint32_t i = 0; i < fileCount; ++i) {
        const size_t entry = fileBase + static_cast<size_t>(i) * kFileStride;
        SwapAt16(data, size, entry + 0x00);
        SwapAt16(data, size, entry + 0x02);
        SwapAt32(data, size, entry + 0x04);
        SwapAt32(data, size, entry + 0x08);
        SwapAt32(data, size, entry + 0x0C);
    }
}

void gcesfa::formats::RegisterRarc(esfa::interface::Registry& registry)
{
    registry.RegisterReader("arc", ParseRarc);
    registry.RegisterWriter("arc", ExportRarc);
    registry.RegisterReader("rarc", ParseRarc);
    registry.RegisterWriter("rarc", ExportRarc);
    registry.RegisterReader("szs", ParseRarc);
    registry.RegisterWriter("szs", ExportRarc);
}
