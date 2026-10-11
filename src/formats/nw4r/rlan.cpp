/**
 * @file rlan.cpp
 *
 * Parser and exporter for Nintendo NW4R RLAN animation format.
 *
 * References:
 *  - nw4r::lyt::res namespace in NW4R headers
 *  - RLAN signature: 0x524C414E
 */

#include "gcesfa/formats/nw4r/rlan.hpp"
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
    SwapU32(data, offset);
}

constexpr size_t kBlockHeaderSize = 8;
constexpr uint32_t kRLVI = 0x524C5649;
constexpr uint32_t kRLTP = 0x524C5450;

static bool InBounds(size_t size, size_t offset, size_t length) {
    return offset <= size && length <= size - offset;
}

static void SwapKeys(uint8_t* data, size_t size, size_t offset, size_t keyNum, bool step) {
    size_t keySize = step ? 8 : 12;
    for (size_t i = 0; i < keyNum && InBounds(size, offset + i * keySize, keySize); ++i) {
        size_t key = offset + i * keySize;
        SwapF32(data, key);
        if (step) {
            SwapU16(data, key + 4);
        } else {
            SwapF32(data, key + 4);
            SwapF32(data, key + 8);
        }
    }
}

static void SwapAnimInfo(uint8_t* data, size_t size, size_t info) {
    if (!InBounds(size, info, 8)) return;

    uint32_t kind = ReadBE32(data + info);
    uint8_t num = data[info + 4];
    SwapU32(data, info);

    bool step = kind == kRLVI || kind == kRLTP;
    for (size_t i = 0; i < num && InBounds(size, info + 8 + i * 4, 4); ++i) {
        uint32_t targetOffset = ReadBE32(data + info + 8 + i * 4);
        SwapU32(data, info + 8 + i * 4);

        size_t target = info + targetOffset;
        if (!InBounds(size, target, 8)) continue;
        uint16_t keyNum = ReadBE16(data + target + 4);
        uint32_t keysOffset = ReadBE32(data + target + 8);
        SwapU16(data, target + 4);
        SwapU32(data, target + 8);
        SwapKeys(data, size, target + keysOffset, keyNum, step);
    }
}

static void SwapAnimContent(uint8_t* data, size_t size, size_t content) {
    if (!InBounds(size, content, 24)) return;

    uint8_t num = data[content + 20];
    for (size_t i = 0; i < num && InBounds(size, content + 24 + i * 4, 4); ++i) {
        uint32_t infoOffset = ReadBE32(data + content + 24 + i * 4);
        SwapU32(data, content + 24 + i * 4);
        SwapAnimInfo(data, size, content + infoOffset);
    }
}

static void SwapAnimBlock(uint8_t* data, size_t size) {
    if (size < 12) return;

    uint16_t fileNum = ReadBE16(data + 4);
    uint16_t animContNum = ReadBE16(data + 6);
    uint32_t contOffsetsOffset = ReadBE32(data + 8);
    SwapU16(data, 0);
    SwapU16(data, 4);
    SwapU16(data, 6);
    SwapU32(data, 8);

    for (size_t i = 0; i < fileNum && InBounds(size, 12 + i * 4, 4); ++i) {
        SwapU32(data, 12 + i * 4);
    }

    if (contOffsetsOffset < kBlockHeaderSize) return;
    size_t table = contOffsetsOffset - kBlockHeaderSize;
    for (size_t i = 0; i < animContNum && InBounds(size, table + i * 4, 4); ++i) {
        uint32_t contentOffset = ReadBE32(data + table + i * 4);
        SwapU32(data, table + i * 4);
        if (contentOffset >= kBlockHeaderSize) {
            SwapAnimContent(data, size, contentOffset - kBlockHeaderSize);
        }
    }
}

static void SwapRlanBlockData(uint32_t blockKind, uint8_t* data, size_t size) {
    switch (blockKind) {
        case 0x70617431:  // pat1
            if (size >= 16) {
                SwapU16(data, 0);
                SwapU16(data, 2);
                SwapU32(data, 4);
                SwapU32(data, 8);
                SwapU16(data, 12);
                SwapU16(data, 14);
            }
            break;
        case 0x70616831:  // pah1
            if (size >= 6) {
                SwapU32(data, 0);
                SwapU16(data, 4);
            }
            break;
        case 0x70616931:  // pai1
            SwapAnimBlock(data, size);
            break;
        default:
            break;
    }
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseRlan(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 20) {
        throw std::runtime_error("RLAN file size too small for header");
    }

    auto rlan = std::make_shared<gcesfa::formats::RlanFile>();

    // Read File Header (20 bytes)
    rlan->header.signature = reader.ReadUInt32();
    rlan->header.byteOrder = reader.ReadUInt16();
    rlan->header.version = reader.ReadUInt16();
    rlan->header.fileSize = reader.ReadUInt32();
    rlan->header.headerSize = reader.ReadUInt16();
    rlan->header.sectionNum = reader.ReadUInt16();

    if (rlan->header.signature != 0x524C414E) { // 'RLAN'
        gcesfa::log(
            gcesfa::LogLevel::Warning,
            "[GCESFA] Non-RLAN signature 0x%08X in '%s'",
            rlan->header.signature, meta.sourceFile.string().c_str());
    }

    // Read Blocks
    rlan->blocks.reserve(rlan->header.sectionNum);
    uint32_t currentOffset = rlan->header.headerSize;

    for (uint16_t i = 0; i < rlan->header.sectionNum; ++i) {
        if (currentOffset + 8 > meta.size) {
            break;
        }

        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        gcesfa::formats::RlanBlock block;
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

        rlan->blocks.push_back(std::move(block));
        currentOffset += block.size;
    }

    gcesfa::log(
        gcesfa::LogLevel::Debug,
        "[GCESFA] RLAN successfully parsed '%s' (%zu blocks)",
        meta.sourceFile.string().c_str(), rlan->blocks.size());

    return rlan;
}

void ExportRlan(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto rlan = std::static_pointer_cast<gcesfa::formats::RlanFile>(asset);
    bool swapToLE = (writer.GetEndianness() != esfa::bit::Endianness::Big);

    // Compute total file size
    uint32_t totalFileSize = rlan->header.headerSize;
    for (const auto& block : rlan->blocks) {
        totalFileSize += 8 + static_cast<uint32_t>(block.data.size());
    }

    // Write File Header
    gcesfa::utils::WriteFourCC(writer, rlan->header.signature);
    writer.Write(rlan->header.byteOrder);
    writer.Write(rlan->header.version);
    writer.Write(totalFileSize);
    writer.Write(rlan->header.headerSize);
    writer.Write(static_cast<uint16_t>(rlan->blocks.size()));

    // Write Blocks
    for (auto block : rlan->blocks) {
        uint32_t blockSize = 8 + static_cast<uint32_t>(block.data.size());

        gcesfa::utils::WriteFourCC(writer, block.kind);
        writer.Write(blockSize);

        if (!block.data.empty()) {
            if (swapToLE) {
                SwapRlanBlockData(block.kind, block.data.data(), block.data.size());
            }
            writer.Write(reinterpret_cast<char*>(block.data.data()), block.data.size());
        }
    }

    gcesfa::log(
        gcesfa::LogLevel::Debug,
        "[GCESFA] RLAN successfully exported %zu blocks (total %u bytes)",
        rlan->blocks.size(), totalFileSize);
}

} // namespace

namespace gcesfa::formats {

void RegisterRlan(esfa::interface::Registry& registry)
{
    registry.RegisterReader("rlan", ParseRlan);
    registry.RegisterWriter("rlan", ExportRlan);
    registry.RegisterReader("brlan", ParseRlan);
    registry.RegisterWriter("brlan", ExportRlan);
}

} // namespace gcesfa::formats
