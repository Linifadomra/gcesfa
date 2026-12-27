/**
 * @file bca.cpp
 *
 * Parser and exporter for Nintendo J3D BCA full joint animation format.
 *
 * References:
 *  - https://mkdd.org/wiki/BCA_(File_Format)
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmTransformFull)
 */

#include "gcesfa/formats/j3d/bca.hpp"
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

std::shared_ptr<esfa::interface::ParsedAsset> ParseBca(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 32) {
        throw std::runtime_error("BCA file size too small for header (minimum 32 bytes)");
    }

    auto bca = std::make_shared<gcesfa::formats::BcaFile>();

    // 1. Read File Header (32 bytes)
    bca->header.magic1 = reader.ReadUInt32();
    bca->header.magic2 = reader.ReadUInt32();
    bca->header.fileSize = reader.ReadUInt32();
    bca->header.blockNum = reader.ReadUInt32();

    if (bca->header.magic1 != 0x4A334431 && bca->header.magic1 != 0x4A334432) { // 'J3D1' / 'J3D2'
        throw std::runtime_error(
            "ParseBca: Invalid magic1 " + gcesfa::utils::FormatFourCC(bca->header.magic1) +
            ", expected 'J3D1' / 'J3D2'");
    }

    for (size_t i = 0; i < 16; ++i) {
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

        if (block.tag == 0x414E4631 && block.data.size() >= 0x1C) { // 'ANF1'
            const uint8_t* p = block.data.data();
            bca->anf1.tag = block.tag;
            bca->anf1.size = block.size;
            bca->anf1.loopMode = p[0];
            bca->anf1.rotFrac = p[1];
            bca->anf1.duration = gcesfa::utils::ReadBE16(p + 0x02);
            bca->anf1.jointNum = gcesfa::utils::ReadBE16(p + 0x04);
            bca->anf1.scaleCount = gcesfa::utils::ReadBE16(p + 0x06);
            bca->anf1.rotCount = gcesfa::utils::ReadBE16(p + 0x08);
            bca->anf1.transCount = gcesfa::utils::ReadBE16(p + 0x0A);
            bca->anf1.jointTableOff = gcesfa::utils::ReadBE32(p + 0x0C);
            bca->anf1.scaleValOff = gcesfa::utils::ReadBE32(p + 0x10);
            bca->anf1.rotValOff = gcesfa::utils::ReadBE32(p + 0x14);
            bca->anf1.transValOff = gcesfa::utils::ReadBE32(p + 0x18);

            gcesfa::utils::ReadBEStructArray(block.data.data(), block.data.size(), bca->anf1.jointTableOff, bca->anf1.jointNum, 0x24, bca->joints,
                [](const uint8_t* ep, gcesfa::formats::BcaJointEntry& joint) {
                    joint.xScale = gcesfa::formats::J3dFullTrack::FromBE(ep);
                    joint.xRot = gcesfa::formats::J3dFullTrack::FromBE(ep + 4);
                    joint.xTrans = gcesfa::formats::J3dFullTrack::FromBE(ep + 8);
                    joint.yScale = gcesfa::formats::J3dFullTrack::FromBE(ep + 12);
                    joint.yRot = gcesfa::formats::J3dFullTrack::FromBE(ep + 16);
                    joint.yTrans = gcesfa::formats::J3dFullTrack::FromBE(ep + 20);
                    joint.zScale = gcesfa::formats::J3dFullTrack::FromBE(ep + 24);
                    joint.zRot = gcesfa::formats::J3dFullTrack::FromBE(ep + 28);
                    joint.zTrans = gcesfa::formats::J3dFullTrack::FromBE(ep + 32);
                });

            gcesfa::utils::ReadBEFloatArray(block.data.data(), block.data.size(), bca->anf1.scaleValOff, bca->anf1.scaleCount, bca->scaleValues);
            gcesfa::utils::ReadBES16Array(block.data.data(), block.data.size(), bca->anf1.rotValOff, bca->anf1.rotCount, bca->rotValues);
            gcesfa::utils::ReadBEFloatArray(block.data.data(), block.data.size(), bca->anf1.transValOff, bca->anf1.transCount, bca->transValues);
        }

        bca->blocks.push_back(std::move(block));
        currentOffset += block.size;
    }

    return bca;
}

void ExportBca(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto bca = std::static_pointer_cast<gcesfa::formats::BcaFile>(asset);
    bool swapToLE = (writer.GetEndianness() != esfa::bit::Endianness::Big);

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
    gcesfa::utils::WriteFourCC(writer, bca->header.magic1);
    gcesfa::utils::WriteFourCC(writer, bca->header.magic2);
    writer.Write(totalFileSize);
    writer.Write(static_cast<uint32_t>(bca->blocks.size()));
    for (size_t i = 0; i < 12; ++i) {
        writer.Write(bca->header.svnRevision[i]);
    }
    if (swapToLE) {
        uint32_t someDataOffset = (static_cast<uint32_t>(bca->header.svnRevision[12]) << 24) |
                                  (static_cast<uint32_t>(bca->header.svnRevision[13]) << 16) |
                                  (static_cast<uint32_t>(bca->header.svnRevision[14]) << 8)  |
                                  static_cast<uint32_t>(bca->header.svnRevision[15]);
        writer.Write(someDataOffset);
    } else {
        for (size_t i = 12; i < 16; ++i) {
            writer.Write(bca->header.svnRevision[i]);
        }
    }

    // 3. Write Blocks
    for (size_t i = 0; i < bca->blocks.size(); ++i) {
        auto block = bca->blocks[i];
        uint32_t alignedSize = alignedBlockSizes[i];

        gcesfa::utils::WriteFourCC(writer, block.tag);
        writer.Write(alignedSize);

        if (!block.data.empty()) {
            if (swapToLE && block.tag == 0x414E4631) {
                gcesfa::formats::SwapANF1(block.data.data(), static_cast<uint32_t>(block.data.size()));
            }

            writer.Write(reinterpret_cast<char*>(block.data.data()), block.data.size());
        }

        uint32_t padSize = alignedSize - (8 + static_cast<uint32_t>(block.data.size()));
        if (padSize > 0) {
            std::vector<char> pad(padSize, 0);
            writer.Write(pad.data(), pad.size());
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
