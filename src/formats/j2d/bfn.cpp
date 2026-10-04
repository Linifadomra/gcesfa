/**
 * @file bfn.cpp
 *
 * Parser and exporter for the Nintendo JSystem BFN (.bfn) binary font format.
 *
 * References:
 *  - https://wiki.cloudmodding.com/zgcn/BFN
 *  - JSystem JUtility (JUTResFont.h, JUTFont.h, ResFONT)
 */

#include "gcesfa/formats/j2d/bfn.hpp"
#include "gcesfa/utils/writer_utils.hpp"
#include "gcesfa/utils/error_utils.hpp"

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"

namespace {

constexpr uint32_t kBfnHeaderSize = 32;
[[maybe_unused]] constexpr uint32_t kBfnAlign = 32;

using gcesfa::utils::Align32;
using gcesfa::utils::WriteBytes;


uint32_t BlockMetadataSize(gcesfa::formats::BfnBlockKind kind)
{
    switch (kind) {
    case gcesfa::formats::BfnBlockKind::Inf1: return 20;
    case gcesfa::formats::BfnBlockKind::Wid1: return 12;
    case gcesfa::formats::BfnBlockKind::Map1: return 18;
    case gcesfa::formats::BfnBlockKind::Gly1: return 32;
    default: return 8;
    }
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseBfn(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    if (meta.size < kBfnHeaderSize) {
        throw std::runtime_error("BFN file size too small for header (minimum 32 bytes)");
    }

    auto bfn = std::make_shared<gcesfa::formats::BfnFile>();

    uint32_t currentOffset = 0;

    // 1. Read BFN Header (32 bytes)
    bfn->header.magic = reader.ReadUInt64();
    bfn->header.fileSize = reader.ReadUInt32();
    bfn->header.blockNum = reader.ReadUInt32();
    for (size_t i = 0; i < bfn->header.padding.size(); ++i) {
        bfn->header.padding[i] = reader.ReadUByte();
    }
    currentOffset += kBfnHeaderSize;

    if (bfn->header.magic != 0x464F4E5462666E31ULL) { // 'FONT' 'bfn1'
        uint32_t magicHigh = static_cast<uint32_t>(bfn->header.magic >> 32);
        uint32_t magicLow = static_cast<uint32_t>(bfn->header.magic & 0xFFFFFFFFULL);
        throw std::runtime_error(
            "ParseBfn: Invalid signature " + gcesfa::utils::FormatFourCC(magicHigh) + " " +
            gcesfa::utils::FormatFourCC(magicLow) + ", expected 'FONTbfn1'");
    }

    auto safeRead = [&](void* dst, size_t len) {
        if (len == 0 || dst == nullptr) return;
        size_t toRead = (currentOffset + len <= meta.size) ? len : (meta.size > currentOffset ? (meta.size - currentOffset) : 0);
        if (toRead > 0) {
            reader.Read(reinterpret_cast<char*>(dst), static_cast<int32_t>(toRead));
            currentOffset += static_cast<uint32_t>(toRead);
        }
    };

    // 2. Read each block
    for (uint32_t s = 0; s < bfn->header.blockNum; ++s) {
        uint32_t tag = reader.ReadUInt32();
        uint32_t size = reader.ReadUInt32();
        currentOffset += 8;

        gcesfa::formats::BfnBlockItem item;
        item.tag = tag;

        switch (tag) {
        case 0x494E4631: { // 'INF1'
            item.kind = gcesfa::formats::BfnBlockKind::Inf1;
            item.inf1.tag = tag;
            item.inf1.size = size;
            item.inf1.fontType = reader.ReadUInt16();
            item.inf1.ascent = reader.ReadUInt16();
            item.inf1.descent = reader.ReadUInt16();
            item.inf1.width = reader.ReadUInt16();
            item.inf1.leading = reader.ReadUInt16();
            item.inf1.defaultCode = reader.ReadUInt16();
            currentOffset += 12;

            if (size > 20) {
                item.inf1.extra.resize(size - 20);
                safeRead(item.inf1.extra.data(), item.inf1.extra.size());
            }
            break;
        }

        case 0x57494431: { // 'WID1'
            item.kind = gcesfa::formats::BfnBlockKind::Wid1;
            item.wid1.tag = tag;
            item.wid1.size = size;
            item.wid1.startCode = reader.ReadUInt16();
            item.wid1.endCode = reader.ReadUInt16();
            currentOffset += 4;

            if (size > 12) {
                item.wid1.data.resize(size - 12);
                safeRead(item.wid1.data.data(), item.wid1.data.size());
            }
            break;
        }

        case 0x4D415031: { // 'MAP1'
            item.kind = gcesfa::formats::BfnBlockKind::Map1;
            item.map1.tag = tag;
            item.map1.size = size;
            item.map1.mappingMethod = reader.ReadUInt16();
            item.map1.startCode = reader.ReadUInt16();
            item.map1.endCode = reader.ReadUInt16();
            item.map1.numEntries = reader.ReadUInt16();
            item.map1.leading = reader.ReadUInt16();
            currentOffset += 10;

            if (size > 18) {
                item.map1.data.resize(size - 18);
                safeRead(item.map1.data.data(), item.map1.data.size());
            }
            break;
        }

        case 0x474C5931: { // 'GLY1'
            item.kind = gcesfa::formats::BfnBlockKind::Gly1;
            item.gly1.tag = tag;
            item.gly1.size = size;
            item.gly1.startCode = reader.ReadUInt16();
            item.gly1.endCode = reader.ReadUInt16();
            item.gly1.cellWidth = reader.ReadUInt16();
            item.gly1.cellHeight = reader.ReadUInt16();
            item.gly1.textureSize = reader.ReadUInt32();
            item.gly1.textureFormat = reader.ReadUInt16();
            item.gly1.numRows = reader.ReadUInt16();
            item.gly1.numColumns = reader.ReadUInt16();
            item.gly1.textureWidth = reader.ReadUInt16();
            item.gly1.textureHeight = reader.ReadUInt16();
            item.gly1.padding = reader.ReadUInt16();
            currentOffset += 24;

            if (size > 32) {
                item.gly1.data.resize(size - 32);
                safeRead(item.gly1.data.data(), item.gly1.data.size());
            }
            break;
        }

        default: {
            item.kind = gcesfa::formats::BfnBlockKind::Generic;
            item.generic.tag = tag;
            item.generic.size = size;

            if (size > 8) {
                item.generic.data.resize(size - 8);
                safeRead(item.generic.data.data(), item.generic.data.size());
            }
            break;
        }
        }

        bfn->blocks.push_back(std::move(item));
    }

    return bfn;
}

using gcesfa::utils::WriteFourCC;
using gcesfa::utils::WriteEightCC;

void ExportBfn(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto bfn = std::static_pointer_cast<gcesfa::formats::BfnFile>(asset);

    writer.SetEndianness(esfa::bit::Endianness::Native);

    // 1. Calculate aligned block sizes and total file size
    uint32_t totalFileSize = kBfnHeaderSize;
    std::vector<uint32_t> blockSizes;
    blockSizes.reserve(bfn->blocks.size());

    for (const auto& item : bfn->blocks) {
        uint32_t metadataSize = BlockMetadataSize(item.kind);
        uint32_t payloadSize = 0;

        switch (item.kind) {
        case gcesfa::formats::BfnBlockKind::Inf1: payloadSize = static_cast<uint32_t>(item.inf1.extra.size()); break;
        case gcesfa::formats::BfnBlockKind::Wid1: payloadSize = static_cast<uint32_t>(item.wid1.data.size()); break;
        case gcesfa::formats::BfnBlockKind::Map1: payloadSize = static_cast<uint32_t>(item.map1.data.size()); break;
        case gcesfa::formats::BfnBlockKind::Gly1: payloadSize = static_cast<uint32_t>(item.gly1.data.size()); break;
        default: payloadSize = static_cast<uint32_t>(item.generic.data.size()); break;
        }

        uint32_t alignedSize = Align32(metadataSize + payloadSize);
        blockSizes.push_back(alignedSize);
        totalFileSize += alignedSize;
    }
    totalFileSize = Align32(totalFileSize);

    // 2. Write BFN Header (32 bytes)
    WriteEightCC(writer, bfn->header.magic);
    writer.Write(totalFileSize);
    writer.Write(static_cast<uint32_t>(bfn->blocks.size()));
    WriteBytes(writer, bfn->header.padding.data(), bfn->header.padding.size());

    // 3. Write each block
    for (size_t i = 0; i < bfn->blocks.size(); ++i) {
        const auto& item = bfn->blocks[i];
        uint32_t alignedSize = blockSizes[i];
        uint32_t contentSize = 0;

        switch (item.kind) {
        case gcesfa::formats::BfnBlockKind::Inf1: {
            WriteFourCC(writer, item.inf1.tag);
            writer.Write(alignedSize);
            writer.Write(item.inf1.fontType);
            writer.Write(item.inf1.ascent);
            writer.Write(item.inf1.descent);
            writer.Write(item.inf1.width);
            writer.Write(item.inf1.leading);
            writer.Write(item.inf1.defaultCode);
            WriteBytes(writer, item.inf1.extra.data(), item.inf1.extra.size());
            contentSize = 20 + static_cast<uint32_t>(item.inf1.extra.size());
            break;
        }

        case gcesfa::formats::BfnBlockKind::Wid1: {
            WriteFourCC(writer, item.wid1.tag);
            writer.Write(alignedSize);
            writer.Write(item.wid1.startCode);
            writer.Write(item.wid1.endCode);
            WriteBytes(writer, item.wid1.data.data(), item.wid1.data.size());
            contentSize = 12 + static_cast<uint32_t>(item.wid1.data.size());
            break;
        }

        case gcesfa::formats::BfnBlockKind::Map1: {
            WriteFourCC(writer, item.map1.tag);
            writer.Write(alignedSize);
            writer.Write(item.map1.mappingMethod);
            writer.Write(item.map1.startCode);
            writer.Write(item.map1.endCode);
            writer.Write(item.map1.numEntries);
            writer.Write(item.map1.leading);
            if (item.map1.mappingMethod == 2 || item.map1.mappingMethod == 3) {
                for (size_t d = 0; d + 1 < item.map1.data.size(); d += 2) {
                    uint16_t val = static_cast<uint16_t>((static_cast<uint16_t>(item.map1.data[d]) << 8) | static_cast<uint16_t>(item.map1.data[d + 1]));
                    writer.Write(val);
                }
            } else {
                WriteBytes(writer, item.map1.data.data(), item.map1.data.size());
            }
            contentSize = 18 + static_cast<uint32_t>(item.map1.data.size());
            break;
        }

        case gcesfa::formats::BfnBlockKind::Gly1: {
            WriteFourCC(writer, item.gly1.tag);
            writer.Write(alignedSize);
            writer.Write(item.gly1.startCode);
            writer.Write(item.gly1.endCode);
            writer.Write(item.gly1.cellWidth);
            writer.Write(item.gly1.cellHeight);
            writer.Write(item.gly1.textureSize);
            writer.Write(item.gly1.textureFormat);
            writer.Write(item.gly1.numRows);
            writer.Write(item.gly1.numColumns);
            writer.Write(item.gly1.textureWidth);
            writer.Write(item.gly1.textureHeight);
            writer.Write(item.gly1.padding);
            WriteBytes(writer, item.gly1.data.data(), item.gly1.data.size());
            contentSize = 32 + static_cast<uint32_t>(item.gly1.data.size());
            break;
        }

        default: {
            WriteFourCC(writer, item.generic.tag);
            writer.Write(alignedSize);
            WriteBytes(writer, item.generic.data.data(), item.generic.data.size());
            contentSize = 8 + static_cast<uint32_t>(item.generic.data.size());
            break;
        }
        }

        while (contentSize < alignedSize) {
            writer.Write(static_cast<uint8_t>(0));
            contentSize++;
        }
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterBfn(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bfn", ParseBfn);
    registry.RegisterWriter("bfn", ExportBfn);
    registry.RegisterReader("bfn1", ParseBfn);
    registry.RegisterWriter("bfn1", ExportBfn);
}

} // namespace gcesfa::formats
