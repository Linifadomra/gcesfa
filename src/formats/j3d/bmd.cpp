/**
 * @file bmd.cpp
 *
 * Parser and exporter for Nintendo J3D BMD and BDL 3D model formats.
 *
 * References:
 *  - https://wiki.cloudmodding.com/zgcn/BMD_and_BDL
 *  - JSystem J3DGraphLoader (J3DModelLoader.h, J3DModelFileData)
 */

#include "gcesfa/formats/audio/bmt.hpp"
#include "gcesfa/formats/j3d/bmd.hpp"
#include "gcesfa/utils/magic_utils.hpp"
#include "gcesfa/utils/writer_utils.hpp"
#include "gcesfa/utils/error_utils.hpp"

#include <algorithm>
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

#include "gcesfa/formats/j3d/j3d.hpp"

namespace {

std::shared_ptr<esfa::interface::ParsedAsset> ParseBmd(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 32) {
        throw std::runtime_error("BMD/BDL file size too small for header (minimum 32 bytes)");
    }

    auto bmd = std::make_shared<gcesfa::formats::BmdFile>();

    // 1. Read File Header (32 bytes)
    bmd->header.magic1 = reader.ReadUInt32();
    bmd->header.magic2 = reader.ReadUInt32();
    bmd->header.fileSize = reader.ReadUInt32();
    bmd->header.blockNum = reader.ReadUInt32();

    if (bmd->header.magic1 != 0x4A334431 && bmd->header.magic1 != 0x4A334432) { // 'J3D1' / 'J3D2'
        throw std::runtime_error(
            "ParseBmd: Invalid magic1 " + gcesfa::utils::FormatFourCC(bmd->header.magic1) +
            ", expected 'J3D1' / 'J3D2'");
    }

    for (size_t i = 0; i < 16; ++i) {
        bmd->header.svnRevision[i] = reader.ReadUByte();
    }

    // 2. Read Blocks
    bmd->blocks.reserve(bmd->header.blockNum);
    uint32_t currentOffset = 32;

    for (uint32_t i = 0; i < bmd->header.blockNum; ++i) {
        if (currentOffset + 8 > meta.size) {
            break;
        }

        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        gcesfa::formats::BmdBlock block;
        block.tag = reader.ReadUInt32();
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

        if (payloadSize > 0) {
            gcesfa::formats::SwapJ3DBlockInPlace(block.tag, block.data.data(), payloadSize);
        }

        if (block.size > 8 + payloadSize) {
            block.size = 8 + payloadSize;
        }

        bmd->blocks.push_back(std::move(block));
        currentOffset += block.size;
    }

    if (meta.size > currentOffset) {
        bmd->trailing.resize(meta.size - currentOffset);
        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(bmd->trailing.data()),
                    static_cast<int32_t>(bmd->trailing.size()));
    }

    return bmd;
}

void ExportBmd(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto bmd = std::static_pointer_cast<gcesfa::formats::BmdFile>(asset);

    // 1. Compute aligned block sizes
    uint32_t totalFileSize = 32;
    std::vector<uint32_t> alignedBlockSizes;
    alignedBlockSizes.reserve(bmd->blocks.size());

    for (const auto& block : bmd->blocks) {
        uint32_t blockSize = 8 + static_cast<uint32_t>(block.data.size());
        if (block.size >= blockSize && block.size <= blockSize + 31u &&
            (bmd->header.fileSize == 0 ||
             totalFileSize + block.size <= bmd->header.fileSize)) {
            blockSize = block.size;
        } else if (blockSize % 32 != 0) {
            blockSize += (32 - (blockSize % 32));
        }
        alignedBlockSizes.push_back(blockSize);
        totalFileSize += blockSize;
    }

    // 2. Write File Header (32 bytes)
    gcesfa::utils::WriteFourCC(writer, bmd->header.magic1);
    gcesfa::utils::WriteFourCC(writer, bmd->header.magic2);
    writer.Write(totalFileSize);
    writer.Write(static_cast<uint32_t>(bmd->blocks.size()));
    for (size_t i = 0; i < 16; ++i) {
        writer.Write(bmd->header.svnRevision[i]);
    }

    // 3. Write Blocks
    for (size_t i = 0; i < bmd->blocks.size(); ++i) {
        const auto& block = bmd->blocks[i];
        uint32_t alignedSize = alignedBlockSizes[i];

        gcesfa::utils::WriteFourCC(writer, block.tag);
        writer.Write(alignedSize);

        if (!block.data.empty()) {
            writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(block.data.data())), block.data.size());
        }

        uint32_t written = 8 + static_cast<uint32_t>(block.data.size());
        if (alignedSize > written) {
            std::vector<char> pad(alignedSize - written, 0);
            writer.Write(pad.data(), pad.size());
        }
    }

    if (!bmd->trailing.empty()) {
        writer.Write(reinterpret_cast<char*>(bmd->trailing.data()), bmd->trailing.size());
    }
}

class RawBmtFile : public esfa::interface::ParsedAsset {
public:
    std::vector<uint8_t> data;
};

std::shared_ptr<esfa::interface::ParsedAsset> ParseBmt(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& ctx)
{
    uint8_t magic[4] = {};
    if (meta.size >= sizeof(magic)) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(magic), sizeof(magic));
    }

    // The bmt extension is shared with the RhythmLib melody table, which has
    // no magic. Only the J3D material table is a J3D2 container.
    if (gcesfa::utils::HasMagic(magic, sizeof(magic), "J3D2", 4)) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        return ParseBmd(reader, meta, ctx);
    }

    auto raw = std::make_shared<RawBmtFile>();
    raw->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(raw->data.data()), static_cast<int32_t>(meta.size));
    }
    gcesfa::formats::SwapBmtInPlace(raw->data.data(), raw->data.size());
    return raw;
}

void ExportBmt(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& ctx)
{
    if (auto raw = std::dynamic_pointer_cast<RawBmtFile>(asset)) {
        gcesfa::utils::WriteBytes(writer, raw->data.data(), raw->data.size());
        return;
    }
    ExportBmd(writer, asset, ctx);
}

} // namespace

namespace gcesfa::formats {

void RegisterBmd(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bmd", ParseBmd);
    registry.RegisterWriter("bmd", ExportBmd);
    registry.RegisterReader("bdl", ParseBmd);
    registry.RegisterWriter("bdl", ExportBmd);
    registry.RegisterReader("bmd3", ParseBmd);
    registry.RegisterWriter("bmd3", ExportBmd);
    registry.RegisterReader("bmd2", ParseBmd);
    registry.RegisterWriter("bmd2", ExportBmd);
    registry.RegisterReader("bdl4", ParseBmd);
    registry.RegisterWriter("bdl4", ExportBmd);
    registry.RegisterReader("bdl3", ParseBmd);
    registry.RegisterWriter("bdl3", ExportBmd);
    registry.RegisterReader("bmt", ParseBmt);
    registry.RegisterWriter("bmt", ExportBmt);
}

} // namespace gcesfa::formats
