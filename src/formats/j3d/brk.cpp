/**
 * @file brk.cpp
 *
 * Parser and exporter for Nintendo J3D BRK TEV color register animation format.
 *
 * References:
 *  - https://wiki.cloudmodding.com/zgcn/BRK
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTevRegKey)
 */

#include "gcesfa/formats/j3d/brk.hpp"
#include "gcesfa/utils/j3d_anim_swap.hpp"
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

namespace {

std::shared_ptr<esfa::interface::ParsedAsset> ParseBrk(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 32) {
        throw std::runtime_error("BRK file size too small for header (minimum 32 bytes)");
    }

    auto brk = std::make_shared<gcesfa::formats::BrkFile>();

    // 1. Read File Header (32 bytes)
    brk->header.magic1 = reader.ReadUInt32();
    brk->header.magic2 = reader.ReadUInt32();
    brk->header.fileSize = reader.ReadUInt32();
    brk->header.blockNum = reader.ReadUInt32();

    if (brk->header.magic1 != 0x4A334431 && brk->header.magic1 != 0x4A334432) { // 'J3D1' / 'J3D2'
        throw std::runtime_error(
            "ParseBrk: Invalid magic1 " + gcesfa::utils::FormatFourCC(brk->header.magic1) +
            ", expected 'J3D1' / 'J3D2'");
    }

    for (size_t i = 0; i < 16; ++i) {
        brk->header.svnRevision[i] = reader.ReadUByte();
    }

    // 2. Read Blocks
    brk->blocks.reserve(brk->header.blockNum);
    uint32_t currentOffset = 32;

    for (uint32_t i = 0; i < brk->header.blockNum; ++i) {
        if (currentOffset + 8 > meta.size) {
            break;
        }

        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        gcesfa::formats::BrkBlock block;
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

        if (block.size > 8 + payloadSize) {
            block.size = 8 + payloadSize;
        }

        brk->blocks.push_back(std::move(block));
        currentOffset += block.size;
    }

    if (meta.size > currentOffset) {
        brk->trailing.resize(meta.size - currentOffset);
        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(brk->trailing.data()),
                    static_cast<int32_t>(brk->trailing.size()));
    }

    return brk;
}

void ExportBrk(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto brk = std::static_pointer_cast<gcesfa::formats::BrkFile>(asset);
    bool swapToLE = (writer.GetEndianness() != esfa::bit::Endianness::Big);

    // 1. Compute aligned block sizes
    uint32_t totalFileSize = 32;
    std::vector<uint32_t> alignedBlockSizes;
    alignedBlockSizes.reserve(brk->blocks.size());

    for (const auto& block : brk->blocks) {
        uint32_t blockSize = 8 + static_cast<uint32_t>(block.data.size());
        if (block.size >= blockSize && block.size <= blockSize + 31u &&
            (brk->header.fileSize == 0 ||
             totalFileSize + block.size <= brk->header.fileSize)) {
            blockSize = block.size;
        } else if (blockSize % 32 != 0) {
            blockSize += (32 - (blockSize % 32));
        }
        alignedBlockSizes.push_back(blockSize);
        totalFileSize += blockSize;
    }

    // 2. Write File Header (32 bytes)
    gcesfa::utils::WriteFourCC(writer, brk->header.magic1);
    gcesfa::utils::WriteFourCC(writer, brk->header.magic2);
    writer.Write(totalFileSize);
    writer.Write(static_cast<uint32_t>(brk->blocks.size()));
    for (size_t i = 0; i < 16; ++i) {
        writer.Write(brk->header.svnRevision[i]);
    }

    // 3. Write Blocks
    for (size_t i = 0; i < brk->blocks.size(); ++i) {
        auto block = brk->blocks[i];
        uint32_t alignedSize = alignedBlockSizes[i];

        gcesfa::utils::WriteFourCC(writer, block.tag);
        writer.Write(alignedSize);

        if (!block.data.empty()) {
            if (swapToLE && block.tag == 0x54524B31) {
                gcesfa::formats::SwapTRK1(block.data.data(), static_cast<uint32_t>(block.data.size()));
            }

            writer.Write(reinterpret_cast<char*>(block.data.data()), block.data.size());
        }

        uint32_t written = 8 + static_cast<uint32_t>(block.data.size());
        if (alignedSize > written) {
            std::vector<char> pad(alignedSize - written, 0);
            writer.Write(pad.data(), pad.size());
        }
    }

    if (!brk->trailing.empty()) {
        writer.Write(reinterpret_cast<char*>(brk->trailing.data()), brk->trailing.size());
    }
}


} // namespace

namespace gcesfa::formats {

void RegisterBrk(esfa::interface::Registry& registry)
{
    registry.RegisterReader("brk", ParseBrk);
    registry.RegisterWriter("brk", ExportBrk);
    registry.RegisterReader("brk1", ParseBrk);
    registry.RegisterWriter("brk1", ExportBrk);
    registry.RegisterReader("brk0", ParseBrk);
    registry.RegisterWriter("brk0", ExportBrk);
}

} // namespace gcesfa::formats
