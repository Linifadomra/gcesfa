/**
 * @file blk.cpp
 *
 * Parser and exporter for Nintendo J3D BLK cluster animation format.
 *
 * References:
 *  - https://mkdd.org/wiki/BLK_(File_Format)
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmClusterKey)
 */

#include "gcesfa/formats/j3d/blk.hpp"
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

std::shared_ptr<esfa::interface::ParsedAsset> ParseBlk(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 32) {
        throw std::runtime_error("BLK file size too small for header (minimum 32 bytes)");
    }

    auto blk = std::make_shared<gcesfa::formats::BlkFile>();

    // 1. Read File Header (32 bytes)
    blk->header.magic1 = reader.ReadUInt32();
    blk->header.magic2 = reader.ReadUInt32();
    blk->header.fileSize = reader.ReadUInt32();
    blk->header.blockNum = reader.ReadUInt32();

    if (blk->header.magic1 != 0x4A334431 && blk->header.magic1 != 0x4A334432) { // 'J3D1' / 'J3D2'
        throw std::runtime_error(
            "ParseBlk: Invalid magic1 " + gcesfa::utils::FormatFourCC(blk->header.magic1) +
            ", expected 'J3D1' / 'J3D2'");
    }

    for (size_t i = 0; i < 16; ++i) {
        blk->header.svnRevision[i] = reader.ReadUByte();
    }

    // 2. Read Blocks
    blk->blocks.reserve(blk->header.blockNum);
    uint32_t currentOffset = 32;

    for (uint32_t i = 0; i < blk->header.blockNum; ++i) {
        if (currentOffset + 8 > meta.size) {
            break;
        }

        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        gcesfa::formats::BlkBlock block;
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

        if (block.tag == 0x434C4B31 && block.data.size() >= 0x10) { // 'CLK1'
            const uint8_t* p = block.data.data();
            blk->clk1.tag = block.tag;
            blk->clk1.size = block.size;
            blk->clk1.loopMode = p[0];
            blk->clk1.padding = p[1];
            blk->clk1.duration = gcesfa::utils::ReadBE16(p + 0x02);
            blk->clk1.clusterNum = gcesfa::utils::ReadBE16(p + 0x04);
            blk->clk1.weightNum = gcesfa::utils::ReadBE16(p + 0x06);
            blk->clk1.tableOff = gcesfa::utils::ReadBE32(p + 0x08);
            blk->clk1.weightOff = gcesfa::utils::ReadBE32(p + 0x0C);

            gcesfa::utils::ReadBEStructArray(block.data.data(), block.data.size(), blk->clk1.tableOff, blk->clk1.clusterNum, 6, blk->clusters,
                [](const uint8_t* cp, gcesfa::formats::BlkClusterEntry& cluster) {
                    cluster.duration = gcesfa::utils::ReadBE16(cp);
                    cluster.offset = gcesfa::utils::ReadBE16(cp + 2);
                    cluster.tangentType = gcesfa::utils::ReadBE16(cp + 4);
                });
        }

        blk->blocks.push_back(std::move(block));
        currentOffset += block.size;
    }

    return blk;
}

void ExportBlk(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto blk = std::static_pointer_cast<gcesfa::formats::BlkFile>(asset);
    bool swapToLE = (writer.GetEndianness() != esfa::bit::Endianness::Big);

    // 1. Calculate Block Sizes and Total File Size
    uint32_t totalFileSize = 32; // Header size
    std::vector<uint32_t> alignedBlockSizes;
    alignedBlockSizes.reserve(blk->blocks.size());

    for (const auto& block : blk->blocks) {
        uint32_t blockSize = 8 + static_cast<uint32_t>(block.data.size());
        if (blockSize % 32 != 0) {
            blockSize += (32 - (blockSize % 32));
        }
        alignedBlockSizes.push_back(blockSize);
        totalFileSize += blockSize;
    }

    // 2. Write File Header (32 bytes)
    gcesfa::utils::WriteFourCC(writer, blk->header.magic1);
    gcesfa::utils::WriteFourCC(writer, blk->header.magic2);
    writer.Write(totalFileSize);
    writer.Write(static_cast<uint32_t>(blk->blocks.size()));
    for (size_t i = 0; i < 16; ++i) {
        writer.Write(blk->header.svnRevision[i]);
    }

    // 3. Write Blocks
    for (size_t i = 0; i < blk->blocks.size(); ++i) {
        auto block = blk->blocks[i];
        uint32_t alignedSize = alignedBlockSizes[i];

        gcesfa::utils::WriteFourCC(writer, block.tag);
        writer.Write(alignedSize);

        if (!block.data.empty()) {
            if (swapToLE && block.tag == 0x434C4B31) {
                gcesfa::formats::SwapCLK1(block.data.data(), static_cast<uint32_t>(block.data.size()));
            }

            writer.Write(reinterpret_cast<char*>(block.data.data()), block.data.size());
        }

        uint32_t written = 8 + static_cast<uint32_t>(block.data.size());
        if (alignedSize > written) {
            std::vector<char> pad(alignedSize - written, 0);
            writer.Write(pad.data(), pad.size());
        }
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterBlk(esfa::interface::Registry& registry)
{
    registry.RegisterReader("blk", ParseBlk);
    registry.RegisterWriter("blk", ExportBlk);
    registry.RegisterReader("blk1", ParseBlk);
    registry.RegisterWriter("blk1", ExportBlk);
    registry.RegisterReader("blk0", ParseBlk);
    registry.RegisterWriter("blk0", ExportBlk);
}

} // namespace gcesfa::formats
