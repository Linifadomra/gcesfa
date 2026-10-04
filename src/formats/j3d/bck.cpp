/**
 * @file bck.cpp
 *
 * Parser and exporter for Nintendo J3D BCK joint transformation animation format.
 *
 * References:
 *  - https://github.com/LordNed/J3D-Model-Viewer
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTransformKeyData)
 */

#include "gcesfa/formats/j3d/bck.hpp"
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

std::shared_ptr<esfa::interface::ParsedAsset> ParseBck(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 32) {
        throw std::runtime_error("BCK file size too small for header (minimum 32 bytes)");
    }

    auto bck = std::make_shared<gcesfa::formats::BckFile>();

    // 1. Read File Header (32 bytes)
    bck->header.magic1 = reader.ReadUInt32();
    bck->header.magic2 = reader.ReadUInt32();
    bck->header.fileSize = reader.ReadUInt32();
    bck->header.blockNum = reader.ReadUInt32();

    if (bck->header.magic1 != 0x4A334431 && bck->header.magic1 != 0x4A334432) { // 'J3D1' / 'J3D2'
        throw std::runtime_error(
            "ParseBck: Invalid magic1 " + gcesfa::utils::FormatFourCC(bck->header.magic1) +
            ", expected 'J3D1' / 'J3D2'");
    }

    for (size_t i = 0; i < 16; ++i) {
        bck->header.svnRevision[i] = reader.ReadUByte();
    }

    // 2. Read Blocks
    bck->blocks.reserve(bck->header.blockNum);
    uint32_t currentOffset = 32;

    for (uint32_t i = 0; i < bck->header.blockNum; ++i) {
        if (currentOffset + 8 > meta.size) {
            break;
        }

        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        gcesfa::formats::BckBlock block;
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

        bck->blocks.push_back(std::move(block));
        currentOffset += block.size;
    }

    const uint32_t seAnmOffset = (static_cast<uint32_t>(bck->header.svnRevision[12]) << 24) |
                                 (static_cast<uint32_t>(bck->header.svnRevision[13]) << 16) |
                                 (static_cast<uint32_t>(bck->header.svnRevision[14]) << 8)  |
                                 static_cast<uint32_t>(bck->header.svnRevision[15]);

    const uint32_t endOfFile = std::min<uint32_t>(bck->header.fileSize, meta.size);

    if (seAnmOffset != 0xFFFFFFFFu && seAnmOffset >= 32 && seAnmOffset < endOfFile) {
        const uint32_t seAnmSize = endOfFile - seAnmOffset;
        reader.Seek(seAnmOffset, esfa::stream::SeekOffsetType::Start);
        bck->seAnmData.resize(seAnmSize);
        reader.Read(reinterpret_cast<char*>(bck->seAnmData.data()), static_cast<int32_t>(seAnmSize));
    }

    return bck;
}

void ExportBck(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto bck = std::static_pointer_cast<gcesfa::formats::BckFile>(asset);
    bool swapToLE = (writer.GetEndianness() != esfa::bit::Endianness::Big);

    // 1. Compute aligned block sizes
    uint32_t totalFileSize = 32;
    std::vector<uint32_t> alignedBlockSizes;
    alignedBlockSizes.reserve(bck->blocks.size());

    for (const auto& block : bck->blocks) {
        uint32_t blockSize = 8 + static_cast<uint32_t>(block.data.size());
        if (blockSize % 32 != 0) {
            blockSize += (32 - (blockSize % 32));
        }
        alignedBlockSizes.push_back(blockSize);
        totalFileSize += blockSize;
    }

    const uint32_t seAnmOffset = totalFileSize;
    if (!bck->seAnmData.empty()) {
        totalFileSize += static_cast<uint32_t>(bck->seAnmData.size());
    }

    // 2. Write File Header (32 bytes)
    gcesfa::utils::WriteFourCC(writer, bck->header.magic1);
    gcesfa::utils::WriteFourCC(writer, bck->header.magic2);
    writer.Write(totalFileSize);
    writer.Write(static_cast<uint32_t>(bck->blocks.size()));
    for (size_t i = 0; i < 12; ++i) {
        writer.Write(bck->header.svnRevision[i]);
    }
    if (!bck->seAnmData.empty()) {
        writer.Write(seAnmOffset);
    } else if (swapToLE) {
        uint32_t someDataOffset = (static_cast<uint32_t>(bck->header.svnRevision[12]) << 24) |
                                  (static_cast<uint32_t>(bck->header.svnRevision[13]) << 16) |
                                  (static_cast<uint32_t>(bck->header.svnRevision[14]) << 8)  |
                                  static_cast<uint32_t>(bck->header.svnRevision[15]);
        writer.Write(someDataOffset);
    } else {
        for (size_t i = 12; i < 16; ++i) {
            writer.Write(bck->header.svnRevision[i]);
        }
    }

    // 3. Write Blocks
    for (size_t i = 0; i < bck->blocks.size(); ++i) {
        auto block = bck->blocks[i];
        uint32_t alignedSize = alignedBlockSizes[i];

        gcesfa::utils::WriteFourCC(writer, block.tag);
        writer.Write(alignedSize);

        if (!block.data.empty()) {
            if (swapToLE && block.tag == 0x414E4B31) {
                gcesfa::formats::SwapANK1(block.data.data(), static_cast<uint32_t>(block.data.size()));
            }

            writer.Write(reinterpret_cast<char*>(block.data.data()), block.data.size());
        }

        uint32_t padSize = alignedSize - (8 + static_cast<uint32_t>(block.data.size()));
        if (padSize > 0) {
            std::vector<char> pad(padSize, 0);
            writer.Write(pad.data(), pad.size());
        }
    }

    if (!bck->seAnmData.empty()) {
        writer.Write(reinterpret_cast<char*>(bck->seAnmData.data()), bck->seAnmData.size());
    }
}


} // namespace

namespace gcesfa::formats {

void RegisterBck(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bck", ParseBck);
    registry.RegisterWriter("bck", ExportBck);
    registry.RegisterReader("bck1", ParseBck);
    registry.RegisterWriter("bck1", ExportBck);
    registry.RegisterReader("bck0", ParseBck);
    registry.RegisterWriter("bck0", ExportBck);
}

} // namespace gcesfa::formats
