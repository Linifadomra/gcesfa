/**
 * @file btk.cpp
 *
 * Parser and exporter for Nintendo J3D BTK texture SRT animation format.
 *
 * References:
 *  - https://pikmintkb.com/wiki/BTK_file
 *  - https://github.com/LordNed/J3D-Model-Viewer
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTextureSRTKeyData)
 */

#include "gcesfa/formats/j3d/btk.hpp"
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

std::shared_ptr<esfa::interface::ParsedAsset> ParseBtk(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 32) {
        throw std::runtime_error("BTK file size too small for header (minimum 32 bytes)");
    }

    auto btk = std::make_shared<gcesfa::formats::BtkFile>();

    // 1. Read File Header (32 bytes)
    btk->header.magic1 = reader.ReadUInt32();
    btk->header.magic2 = reader.ReadUInt32();
    btk->header.fileSize = reader.ReadUInt32();
    btk->header.blockNum = reader.ReadUInt32();

    if (btk->header.magic1 != 0x4A334431 && btk->header.magic1 != 0x4A334432) { // 'J3D1' / 'J3D2'
        throw std::runtime_error(
            "ParseBtk: Invalid magic1 " + gcesfa::utils::FormatFourCC(btk->header.magic1) +
            ", expected 'J3D1' / 'J3D2'");
    }

    for (size_t i = 0; i < 16; ++i) {
        btk->header.svnRevision[i] = reader.ReadUByte();
    }

    // 2. Read Blocks
    btk->blocks.reserve(btk->header.blockNum);
    uint32_t currentOffset = 32;

    for (uint32_t i = 0; i < btk->header.blockNum; ++i) {
        if (currentOffset + 8 > meta.size) {
            break;
        }

        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        gcesfa::formats::BtkBlock block;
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

        btk->blocks.push_back(std::move(block));
        currentOffset += block.size;
    }

    if (meta.size > currentOffset) {
        btk->trailing.resize(meta.size - currentOffset);
        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(btk->trailing.data()),
                    static_cast<int32_t>(btk->trailing.size()));
    }

    return btk;
}

void ExportBtk(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto btk = std::static_pointer_cast<gcesfa::formats::BtkFile>(asset);
    bool swapToLE = (writer.GetEndianness() != esfa::bit::Endianness::Big);

    // 1. Compute aligned block sizes
    uint32_t totalFileSize = 32;
    std::vector<uint32_t> alignedBlockSizes;
    alignedBlockSizes.reserve(btk->blocks.size());

    for (const auto& block : btk->blocks) {
        uint32_t blockSize = 8 + static_cast<uint32_t>(block.data.size());
        if (block.size >= blockSize && block.size <= blockSize + 31u &&
            (btk->header.fileSize == 0 ||
             totalFileSize + block.size <= btk->header.fileSize)) {
            blockSize = block.size;
        } else if (blockSize % 32 != 0) {
            blockSize += (32 - (blockSize % 32));
        }
        alignedBlockSizes.push_back(blockSize);
        totalFileSize += blockSize;
    }

    // 2. Write File Header (32 bytes)
    gcesfa::utils::WriteFourCC(writer, btk->header.magic1);
    gcesfa::utils::WriteFourCC(writer, btk->header.magic2);
    writer.Write(totalFileSize);
    writer.Write(static_cast<uint32_t>(btk->blocks.size()));
    for (size_t i = 0; i < 16; ++i) {
        writer.Write(btk->header.svnRevision[i]);
    }

    // 3. Write Blocks
    for (size_t i = 0; i < btk->blocks.size(); ++i) {
        auto block = btk->blocks[i];
        uint32_t alignedSize = alignedBlockSizes[i];

        gcesfa::utils::WriteFourCC(writer, block.tag);
        writer.Write(alignedSize);

        if (!block.data.empty()) {
            if (swapToLE && block.tag == 0x54544B31) {
                gcesfa::formats::SwapTTK1(block.data.data(), static_cast<uint32_t>(block.data.size()));
            }

            writer.Write(reinterpret_cast<char*>(block.data.data()), block.data.size());
        }

        uint32_t written = 8 + static_cast<uint32_t>(block.data.size());
        if (alignedSize > written) {
            std::vector<char> pad(alignedSize - written, 0);
            writer.Write(pad.data(), pad.size());
        }
    }

    if (!btk->trailing.empty()) {
        writer.Write(reinterpret_cast<char*>(btk->trailing.data()), btk->trailing.size());
    }
}


} // namespace

namespace gcesfa::formats {

void RegisterBtk(esfa::interface::Registry& registry)
{
    registry.RegisterReader("btk", ParseBtk);
    registry.RegisterWriter("btk", ExportBtk);
    registry.RegisterReader("btk1", ParseBtk);
    registry.RegisterWriter("btk1", ExportBtk);
    registry.RegisterReader("btk0", ParseBtk);
    registry.RegisterWriter("btk0", ExportBtk);
}

} // namespace gcesfa::formats
