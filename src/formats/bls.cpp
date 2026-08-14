/**
 * @file bls.cpp
 *
 * Parser and exporter for Nintendo J3D BLS cluster deformation format.
 *
 * References:
 *  - https://mkdd.org/wiki/BLS_(File_Format)
 *  - JSystem J3DGraphLoader (J3DClusterLoader.h, J3DSkinDeform.h)
 */

#include "gcesfa/formats/bls.hpp"
#include "gcesfa/utils/j3d_anim_swap.hpp"
#include "gcesfa/utils/writer_utils.hpp"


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

std::shared_ptr<esfa::interface::ParsedAsset> ParseBls(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 32) {
        throw std::runtime_error("BLS file size too small for header");
    }

    auto bls = std::make_shared<gcesfa::formats::BlsFile>();

    // 1. Read File Header (32 bytes)
    bls->header.magic1 = reader.ReadUInt32();
    bls->header.magic2 = reader.ReadUInt32();
    bls->header.fileSize = reader.ReadUInt32();
    bls->header.blockNum = reader.ReadUInt32();
    for (int i = 0; i < 16; ++i) {
        bls->header.svnRevision[i] = reader.ReadUByte();
    }

    // 2. Read Blocks
    bls->blocks.reserve(bls->header.blockNum);
    uint32_t currentOffset = 32;

    for (uint32_t i = 0; i < bls->header.blockNum; ++i) {
        if (currentOffset + 8 > meta.size) {
            break;
        }

        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        gcesfa::formats::BlsBlock block;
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

        bls->blocks.push_back(std::move(block));
        currentOffset += block.size;
    }

    return bls;
}

void ExportBls(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto bls = std::static_pointer_cast<gcesfa::formats::BlsFile>(asset);
    bool swapToLE = (writer.GetEndianness() != esfa::bit::Endianness::Big);

    // 1. Calculate Block Sizes and Total File Size
    uint32_t totalFileSize = 32; // Header size
    std::vector<uint32_t> alignedBlockSizes;
    alignedBlockSizes.reserve(bls->blocks.size());

    for (const auto& block : bls->blocks) {
        uint32_t blockSize = 8 + static_cast<uint32_t>(block.data.size());
        if (blockSize % 32 != 0) {
            blockSize += (32 - (blockSize % 32));
        }
        alignedBlockSizes.push_back(blockSize);
        totalFileSize += blockSize;
    }

    // 2. Write File Header (32 bytes)
    gcesfa::utils::WriteFourCC(writer, bls->header.magic1);
    gcesfa::utils::WriteFourCC(writer, bls->header.magic2);
    writer.Write(totalFileSize);
    writer.Write(static_cast<uint32_t>(bls->blocks.size()));
    for (int i = 0; i < 16; ++i) {
        writer.Write(bls->header.svnRevision[i]);
    }

    // 3. Write Blocks
    for (size_t i = 0; i < bls->blocks.size(); ++i) {
        auto block = bls->blocks[i];
        uint32_t alignedSize = alignedBlockSizes[i];

        gcesfa::utils::WriteFourCC(writer, block.tag);
        writer.Write(alignedSize);

        if (!block.data.empty()) {
            if (swapToLE && block.tag == 0x434C4631) {
                gcesfa::formats::SwapCLF1(block.data.data(), static_cast<uint32_t>(block.data.size()));
            }

            writer.Write(reinterpret_cast<char*>(block.data.data()), static_cast<int32_t>(block.data.size()));
        }

        uint32_t written = 8 + static_cast<uint32_t>(block.data.size());
        if (alignedSize > written) {
            std::vector<char> pad(alignedSize - written, 0);
            writer.Write(pad.data(), static_cast<int32_t>(pad.size()));
        }
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterBls(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bls", ParseBls);
    registry.RegisterWriter("bls", ExportBls);
    registry.RegisterReader("bls1", ParseBls);
    registry.RegisterWriter("bls1", ExportBls);
    registry.RegisterReader("bls0", ParseBls);
    registry.RegisterWriter("bls0", ExportBls);
}

} // namespace gcesfa::formats
