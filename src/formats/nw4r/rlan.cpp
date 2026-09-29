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

static void SwapS16(uint8_t* data, size_t offset) {
    uint16_t value = ReadBE16(data + offset);
    std::memcpy(data + offset, &value, sizeof(value));
}

static void SwapF32(uint8_t* data, size_t offset) {
    uint32_t temp = ReadBE32(data + offset);
    std::memcpy(data + offset, &temp, sizeof(temp));
}

static void SwapRlanBlockData(uint32_t blockKind, uint8_t* data, size_t size) {
    if (size < 8) return;

    const uint32_t pai1 = 0x70616931;  // 'pai1' - Pane Anim Info
    const uint32_t pat1 = 0x70617431;  // 'pat1' - Pane Anim Tag
    const uint32_t pah1 = 0x70616831;  // 'pah1' - Pane Anim Share
    const uint32_t RLPA = 0x524C5041;  // 'RLPA' - Pane animation
    const uint32_t RLVI = 0x524C5649;  // 'RLVI' - Visibility animation
    const uint32_t RLVC = 0x524C5643;  // 'RLVC' - Vertex color animation
    const uint32_t RLMC = 0x524C4D43;  // 'RLMC' - Material color animation
    const uint32_t RLTS = 0x524C5453;  // 'RLTS' - Texture SRT animation
    const uint32_t RLTP = 0x524C5450;  // 'RLTP' - Texture pattern animation
    const uint32_t RLIM = 0x524C494D;  // 'RLIM' - Indirect animation

    // pat1: tagOrder (u16), groupNum (u16), nameOffset (u32), groupsOffset (u32)
    // startFrame (s16), endFrame (s16), flag (u8), padding[3]
    if (blockKind == pat1 && size >= 20) {
        SwapU16(data, 0);    // tagOrder
        SwapU16(data, 2);    // groupNum
        SwapU32(data, 4);    // nameOffset
        SwapU32(data, 8);    // groupsOffset
        SwapS16(data, 12);   // startFrame
        SwapS16(data, 14);   // endFrame
    }
    // pah1: animShareInfoOffset (u32), shareNum (u16), padding (u16)
    else if (blockKind == pah1 && size >= 8) {
        SwapU32(data, 0);    // animShareInfoOffset
        SwapU16(data, 4);    // shareNum
    }
    // Animation blocks: frameSize (u16), loop (u8), padding (u8), fileNum (u16), animContNum (u16)
    // animContOffsetsOffset (u32)
    else if ((blockKind == RLPA || blockKind == RLVI || blockKind == RLVC ||
              blockKind == RLMC || blockKind == RLTS || blockKind == RLTP ||
              blockKind == RLIM) && size >= 12) {
        SwapU16(data, 0);    // frameSize
        SwapU16(data, 4);    // fileNum
        SwapU16(data, 6);    // animContNum
        SwapU32(data, 8);    // animContOffsetsOffset
    }
    // pai1: Generic animation info block - swap offsets
    else if (blockKind == pai1 && size >= 8) {
        SwapU32(data, 0);    // kind
        // Rest depends on animation content structure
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
    rlan->header.dataBlocks = reader.ReadUInt16();

    if (rlan->header.signature != 0x524C414E) { // 'RLAN'
        gcesfa::log(
            gcesfa::LogLevel::Warning,
            "[GCESFA] Non-RLAN signature 0x%08X in '%s'",
            rlan->header.signature, meta.sourceFile.string().c_str());
    }

    // Read Blocks
    rlan->blocks.reserve(rlan->header.dataBlocks);
    uint32_t currentOffset = rlan->header.headerSize;

    for (uint16_t i = 0; i < rlan->header.dataBlocks; ++i) {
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
