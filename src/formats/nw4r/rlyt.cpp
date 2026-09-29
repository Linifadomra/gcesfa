/**
 * @file rlyt.cpp
 *
 * Parser and exporter for Nintendo NW4R RLYT layout format.
 *
 * References:
 *  - nw4r::lyt::res namespace in NW4R headers
 */

#include "gcesfa/formats/nw4r/rlyt.hpp"
#include "gcesfa/utils/writer_utils.hpp"
#include "gcesfa/logger.hpp"

#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/stream.hpp"

namespace {

using gcesfa::utils::ReadBE32;
using gcesfa::utils::ReadBE16;

static void SwapU32(uint8_t* data, size_t offset) {
    uint32_t value = ReadBE32(data + offset);
    std::memcpy(data + offset, &value, sizeof(value));
}

static void SwapU16(uint8_t* data, size_t offset) {
    uint16_t value = ReadBE16(data + offset);
    std::memcpy(data + offset, &value, sizeof(value));
}

static void SwapF32(uint8_t* data, size_t offset) {
    uint32_t temp = ReadBE32(data + offset);
    std::memcpy(data + offset, &temp, sizeof(temp));
}

constexpr size_t kBlockHeaderSize = 8;
constexpr size_t kPaneSize = 68;

static bool InBounds(size_t size, size_t offset, size_t length) {
    return offset <= size && length <= size - offset;
}

static void SwapF32Array(uint8_t* data, size_t size, size_t offset, size_t count) {
    for (size_t i = 0; i < count && InBounds(size, offset + i * 4, 4); ++i) {
        SwapF32(data, offset + i * 4);
    }
}

static void SwapPane(uint8_t* data, size_t size) {
    SwapF32Array(data, size, 28, 10);
}

static void SwapPicture(uint8_t* data, size_t size) {
    if (!InBounds(size, kPaneSize, 20)) return;
    for (size_t i = 0; i < 4; ++i) SwapU32(data, kPaneSize + i * 4);
    SwapU16(data, kPaneSize + 16);
    SwapF32Array(data, size, kPaneSize + 20, data[kPaneSize + 18] * 8u);
}

static void SwapTextBox(uint8_t* data, size_t size) {
    if (!InBounds(size, kPaneSize, 40)) return;
    uint32_t textStrOffset = ReadBE32(data + 80);
    uint16_t textStrBytes = ReadBE16(data + 70);
    for (size_t i = 0; i < 4; ++i) SwapU16(data, 68 + i * 2);
    SwapU32(data, 80);
    SwapU32(data, 84);
    SwapU32(data, 88);
    SwapF32Array(data, size, 92, 4);

    if (textStrOffset >= kBlockHeaderSize) {
        size_t strStart = textStrOffset - kBlockHeaderSize;
        for (size_t i = 0; i + 2 <= textStrBytes && InBounds(size, strStart + i, 2); i += 2) {
            SwapU16(data, strStart + i);
        }
    }
}

static void SwapWindow(uint8_t* data, size_t size) {
    if (!InBounds(size, kPaneSize, 28)) return;
    SwapF32Array(data, size, 68, 4);

    uint8_t frameNum = data[84];
    uint32_t contentOffset = ReadBE32(data + 88);
    uint32_t frameTableOffset = ReadBE32(data + 92);
    SwapU32(data, 88);
    SwapU32(data, 92);

    if (contentOffset >= kBlockHeaderSize) {
        size_t content = contentOffset - kBlockHeaderSize;
        if (InBounds(size, content, 20)) {
            for (size_t i = 0; i < 4; ++i) SwapU32(data, content + i * 4);
            SwapU16(data, content + 16);
            SwapF32Array(data, size, content + 20, data[content + 18] * 8u);
        }
    }

    if (frameTableOffset >= kBlockHeaderSize) {
        size_t table = frameTableOffset - kBlockHeaderSize;
        for (size_t i = 0; i < frameNum && InBounds(size, table + i * 4, 4); ++i) {
            uint32_t frameOffset = ReadBE32(data + table + i * 4);
            SwapU32(data, table + i * 4);
            if (frameOffset >= kBlockHeaderSize && InBounds(size, frameOffset - kBlockHeaderSize, 4)) {
                SwapU16(data, frameOffset - kBlockHeaderSize);
            }
        }
    }
}

static void SwapMaterial(uint8_t* mat, size_t avail) {
    constexpr size_t kMaterialSize = 64;
    if (avail < kMaterialSize) return;

    for (size_t i = 0; i < 12; ++i) SwapU16(mat, 20 + i * 2);
    uint32_t bits = ReadBE32(mat + 60);
    SwapU32(mat, 60);

    size_t texMapNum = bits & 0xF;
    size_t texSrtNum = (bits >> 4) & 0xF;
    size_t coordGenNum = (bits >> 8) & 0xF;
    size_t indSrtNum = (bits >> 13) & 0x3;
    size_t indStageNum = (bits >> 15) & 0x7;
    size_t tevStageNum = (bits >> 18) & 0x1F;

    size_t off = kMaterialSize;
    for (size_t i = 0; i < texMapNum && InBounds(avail, off, 4); ++i, off += 4) {
        SwapU16(mat, off);
    }
    for (size_t i = 0; i < texSrtNum && InBounds(avail, off, 20); ++i, off += 20) {
        SwapF32Array(mat, avail, off, 5);
    }
    off += coordGenNum * 4;
    off += ((bits >> 25) & 1) * 4;
    off += ((bits >> 27) & 1) * 4;
    off += ((bits >> 12) & 1) * 4;
    for (size_t i = 0; i < indSrtNum && InBounds(avail, off, 20); ++i, off += 20) {
        SwapF32Array(mat, avail, off, 5);
    }
    off += indStageNum * 4;
    off += tevStageNum * 16;
}

static void SwapMaterialList(uint8_t* data, size_t size) {
    if (size < 4) return;
    uint16_t matNum = ReadBE16(data);
    SwapU16(data, 0);

    std::vector<uint32_t> offsets;
    for (size_t i = 0; i < matNum && InBounds(size, 4 + i * 4, 4); ++i) {
        offsets.push_back(ReadBE32(data + 4 + i * 4));
        SwapU32(data, 4 + i * 4);
    }

    for (uint32_t offset : offsets) {
        if (offset < kBlockHeaderSize) continue;
        size_t start = offset - kBlockHeaderSize;
        if (start < size) SwapMaterial(data + start, size - start);
    }
}

static void SwapNameTable(uint8_t* data, size_t size) {
    if (size < 4) return;
    uint16_t num = ReadBE16(data);
    SwapU16(data, 0);
    for (size_t i = 0; i < num && InBounds(size, 4 + i * 8, 4); ++i) {
        SwapU32(data, 4 + i * 8);
    }
}

static void SwapUserData(uint8_t* data, size_t size) {
    if (size < 4) return;
    uint16_t num = ReadBE16(data);
    SwapU16(data, 0);

    for (size_t i = 0; i < num; ++i) {
        size_t entry = 4 + i * 12;
        if (!InBounds(size, entry, 12)) break;

        uint32_t dataOffset = ReadBE32(data + entry + 4);
        uint16_t dataNum = ReadBE16(data + entry + 8);
        uint8_t type = data[entry + 10];
        SwapU32(data, entry);
        SwapU32(data, entry + 4);
        SwapU16(data, entry + 8);

        if (type == 1 || type == 2) {
            size_t values = entry + dataOffset;
            for (size_t j = 0; j < dataNum && InBounds(size, values + j * 4, 4); ++j) {
                SwapU32(data, values + j * 4);
            }
        }
    }
}

static void SwapRlytBlockData(uint32_t blockKind, uint8_t* data, size_t size, gcesfa::formats::RlytFile* /*rlyt*/) {
    switch (blockKind) {
        case 0x6C797431:  // lyt1
            if (size >= 12) SwapF32Array(data, size, 4, 2);
            break;
        case 0x70616E31:  // pan1
        case 0x626E6431:  // bnd1
            if (size >= kPaneSize) SwapPane(data, size);
            break;
        case 0x70696331:  // pic1
            if (size >= kPaneSize) {
                SwapPane(data, size);
                SwapPicture(data, size);
            }
            break;
        case 0x74787431:  // txt1
            if (size >= kPaneSize) {
                SwapPane(data, size);
                SwapTextBox(data, size);
            }
            break;
        case 0x776E6431:  // wnd1
            if (size >= kPaneSize) {
                SwapPane(data, size);
                SwapWindow(data, size);
            }
            break;
        case 0x6D617431:  // mat1
            SwapMaterialList(data, size);
            break;
        case 0x74786C31:  // txl1
        case 0x666E6C31:  // fnl1
            SwapNameTable(data, size);
            break;
        case 0x67727031:  // grp1
            if (size >= 20) SwapU16(data, 16);
            break;
        case 0x75736431:  // usd1
            SwapUserData(data, size);
            break;
        default:
            break;
    }
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseRlyt(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 20) {
        throw std::runtime_error("RLYT file size too small for header");
    }

    auto rlyt = std::make_shared<gcesfa::formats::RlytFile>();
    rlyt->sourceFile = meta.sourceFile.string();  // Store for debugging

    // Read File Header (20 bytes)
    rlyt->header.signature = reader.ReadUInt32();
    rlyt->header.byteOrder = reader.ReadUInt16();
    rlyt->header.version = reader.ReadUInt16();
    rlyt->header.fileSize = reader.ReadUInt32();
    rlyt->header.headerSize = reader.ReadUInt16();
    rlyt->header.dataBlocks = reader.ReadUInt16();

    if (rlyt->header.signature != 0x524C5954) { // 'RLYT'
        gcesfa::log(
            gcesfa::LogLevel::Warning,
            "[GCESFA] Non-RLYT signature 0x%08X in '%s'",
            rlyt->header.signature, meta.sourceFile.string().c_str());
    }

    // Read Blocks
    rlyt->blocks.reserve(rlyt->header.dataBlocks);
    uint32_t currentOffset = rlyt->header.headerSize;

    for (uint16_t i = 0; i < rlyt->header.dataBlocks; ++i) {
        if (currentOffset + 8 > meta.size) {
            break;
        }

        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        gcesfa::formats::RlytBlock block;
        block.kind = reader.ReadUInt32();
        block.size = reader.ReadUInt32();

        if (block.size < 8) {
            break;
        }

        uint32_t payloadSize = block.size - 8;
        uint32_t available = (meta.size > currentOffset + 8) ? (meta.size - (currentOffset + 8)) : 0;
        if (payloadSize > available) {
            payloadSize = available;
        }

        block.data.resize(payloadSize);
        if (payloadSize > 0) {
            reader.Read(reinterpret_cast<char*>(block.data.data()), static_cast<int32_t>(payloadSize));
        }

        rlyt->blocks.push_back(std::move(block));
        currentOffset += block.size;
    }

    gcesfa::log(
        gcesfa::LogLevel::Warning,
        "[GCESFA] *** RLYT PARSED: '%s' (%zu blocks)",
        meta.sourceFile.string().c_str(), rlyt->blocks.size());

    return rlyt;
}

void ExportRlyt(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto rlyt = std::static_pointer_cast<gcesfa::formats::RlytFile>(asset);
    bool swapToLE = (writer.GetEndianness() != esfa::bit::Endianness::Big);

    // Compute total file size
    uint32_t totalFileSize = rlyt->header.headerSize;
    for (const auto& block : rlyt->blocks) {
        totalFileSize += 8 + static_cast<uint32_t>(block.data.size());
    }

    // Write File Header
    gcesfa::utils::WriteFourCC(writer, rlyt->header.signature);
    writer.Write(rlyt->header.byteOrder);
    writer.Write(rlyt->header.version);
    writer.Write(totalFileSize);
    writer.Write(rlyt->header.headerSize);
    writer.Write(static_cast<uint16_t>(rlyt->blocks.size()));

    // Write Blocks
    for (auto block : rlyt->blocks) {
        uint32_t blockSize = 8 + static_cast<uint32_t>(block.data.size());

        gcesfa::utils::WriteFourCC(writer, block.kind);
        writer.Write(blockSize);

        if (!block.data.empty()) {
            if (swapToLE) {
                SwapRlytBlockData(block.kind, block.data.data(), block.data.size(), rlyt.get());
            }
            writer.Write(reinterpret_cast<char*>(block.data.data()), block.data.size());
        }
    }

    gcesfa::log(
        gcesfa::LogLevel::Warning,
        "[GCESFA] *** RLYT EXPORTED: '%s' - %zu blocks (total %u bytes)",
        rlyt->sourceFile.c_str(), rlyt->blocks.size(), totalFileSize);
}

} // namespace

namespace gcesfa::formats {

void RegisterRlyt(esfa::interface::Registry& registry)
{
    registry.RegisterReader("rlyt", ParseRlyt);
    registry.RegisterWriter("rlyt", ExportRlyt);
    registry.RegisterReader("brlyt", ParseRlyt);
    registry.RegisterWriter("brlyt", ExportRlyt);
}

} // namespace gcesfa::formats
