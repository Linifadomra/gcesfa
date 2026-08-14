/**
 * @file bca.cpp
 *
 * Parser and exporter for Nintendo J3D BCA full joint animation format.
 *
 * References:
 *  - https://mkdd.org/wiki/BCA_(File_Format)
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTransformFull)
 */

#include "gcesfa/formats/bca.hpp"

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

std::shared_ptr<esfa::interface::ParsedAsset> ParseBca(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    if (meta.size < 32) {
        throw std::runtime_error("BCA file size too small for header");
    }

    auto bca = std::make_shared<gcesfa::formats::BcaFile>();

    // 1. Read File Header (32 bytes)
    bca->header.magic1 = reader.ReadUInt32();
    bca->header.magic2 = reader.ReadUInt32();
    bca->header.fileSize = reader.ReadUInt32();
    bca->header.blockNum = reader.ReadUInt32();
    for (int i = 0; i < 16; ++i) {
        bca->header.svnRevision[i] = reader.ReadUByte();
    }

    // 2. Read Blocks
    bca->blocks.reserve(bca->header.blockNum);
    uint32_t currentOffset = 32;

    for (uint32_t i = 0; i < bca->header.blockNum; ++i) {
        if (currentOffset + 8 > meta.size) {
            break;
        }

        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        gcesfa::formats::BcaBlock block;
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

        bca->blocks.push_back(std::move(block));
        currentOffset += block.size;
    }

    return bca;
}

static void WriteFourCC(esfa::binary::Writer& writer, uint32_t tag) {
    char bytes[4] = {
        static_cast<char>((tag >> 24) & 0xFF),
        static_cast<char>((tag >> 16) & 0xFF),
        static_cast<char>((tag >> 8) & 0xFF),
        static_cast<char>(tag & 0xFF)
    };
    writer.Write(bytes, 4);
}

void ExportBca(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto bca = std::static_pointer_cast<gcesfa::formats::BcaAnimation>(asset);

    writer.SetEndianness(esfa::bit::Endianness::Native);

    // 1. Compute aligned block sizes
    uint32_t totalFileSize = 32;
    std::vector<uint32_t> alignedBlockSizes;
    alignedBlockSizes.reserve(bca->blocks.size());

    for (const auto& block : bca->blocks) {
        uint32_t blockSize = 8 + static_cast<uint32_t>(block.data.size());
        if (blockSize % 32 != 0) {
            blockSize += (32 - (blockSize % 32));
        }
        alignedBlockSizes.push_back(blockSize);
        totalFileSize += blockSize;
    }

    // 2. Write File Header (32 bytes)
    WriteFourCC(writer, bca->header.magic1);
    WriteFourCC(writer, bca->header.magic2);
    writer.Write(totalFileSize);
    writer.Write(static_cast<uint32_t>(bca->blocks.size()));
    for (int i = 0; i < 16; ++i) {
        writer.Write(bca->header.svnRevision[i]);
    }

    // 3. Write Blocks
    for (size_t i = 0; i < bca->blocks.size(); ++i) {
        const auto& block = bca->blocks[i];
        uint32_t alignedSize = alignedBlockSizes[i];

        WriteFourCC(writer, block.tag);
        writer.Write(alignedSize);

        if (!block.data.empty()) {
            writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(block.data.data())), static_cast<int32_t>(block.data.size()));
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

void RegisterBca(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bca", ParseBca);
    registry.RegisterWriter("bca", ExportBca);
    registry.RegisterReader("bca1", ParseBca);
    registry.RegisterWriter("bca1", ExportBca);
    registry.RegisterReader("bca0", ParseBca);
    registry.RegisterWriter("bca0", ExportBca);
}

} // namespace gcesfa::formats
