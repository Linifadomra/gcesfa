/**
 * @file bpk.cpp
 *
 * Parser and exporter for Nintendo J3D BPK material color animation format.
 *
 * References:
 *  - https://mkdd.org/wiki/BPK_(File_Format)
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmColorKey)
 */

#include "gcesfa/formats/j3d/bpk.hpp"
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

std::shared_ptr<esfa::interface::ParsedAsset> ParseBpk(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 32) {
        throw std::runtime_error("BPK file size too small for header (minimum 32 bytes)");
    }

    auto bpk = std::make_shared<gcesfa::formats::BpkFile>();

    // 1. Read File Header (32 bytes)
    bpk->header.magic1 = reader.ReadUInt32();
    bpk->header.magic2 = reader.ReadUInt32();
    bpk->header.fileSize = reader.ReadUInt32();
    bpk->header.blockNum = reader.ReadUInt32();

    if (bpk->header.magic1 != 0x4A334431 && bpk->header.magic1 != 0x4A334432) { // 'J3D1' / 'J3D2'
        throw std::runtime_error(
            "ParseBpk: Invalid magic1 " + gcesfa::utils::FormatFourCC(bpk->header.magic1) +
            ", expected 'J3D1' / 'J3D2'");
    }

    for (size_t i = 0; i < 16; ++i) {
        bpk->header.svnRevision[i] = reader.ReadUByte();
    }

    // 2. Read Blocks
    bpk->blocks.reserve(bpk->header.blockNum);
    uint32_t currentOffset = 32;

    for (uint32_t i = 0; i < bpk->header.blockNum; ++i) {
        if (currentOffset + 8 > meta.size) {
            break;
        }

        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        gcesfa::formats::BpkBlock block;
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

        if (block.tag == 0x50414B31 && block.data.size() >= 0x2C) { // 'PAK1'
            const uint8_t* p = block.data.data();
            bpk->pak1.tag = block.tag;
            bpk->pak1.size = block.size;
            bpk->pak1.loopMode = p[0];
            bpk->pak1.padding = p[1];
            bpk->pak1.duration = gcesfa::utils::ReadBE16(p + 0x02);
            bpk->pak1.updateMatNum = gcesfa::utils::ReadBE16(p + 0x04);
            bpk->pak1.rCount = gcesfa::utils::ReadBE16(p + 0x06);
            bpk->pak1.gCount = gcesfa::utils::ReadBE16(p + 0x08);
            bpk->pak1.bCount = gcesfa::utils::ReadBE16(p + 0x0A);
            bpk->pak1.aCount = gcesfa::utils::ReadBE16(p + 0x0C);
            bpk->pak1.tableOff = gcesfa::utils::ReadBE32(p + 0x0E);
            bpk->pak1.matIdOff = gcesfa::utils::ReadBE32(p + 0x12);
            bpk->pak1.nameTabOff = gcesfa::utils::ReadBE32(p + 0x16);
            bpk->pak1.rValOff = gcesfa::utils::ReadBE32(p + 0x1A);
            bpk->pak1.gValOff = gcesfa::utils::ReadBE32(p + 0x1E);
            bpk->pak1.bValOff = gcesfa::utils::ReadBE32(p + 0x22);
            bpk->pak1.aValOff = gcesfa::utils::ReadBE32(p + 0x26);

            gcesfa::utils::ReadBEStructArray(block.data.data(), block.data.size(), bpk->pak1.tableOff, bpk->pak1.updateMatNum, 0x18, bpk->animations,
                [](const uint8_t* ep, gcesfa::formats::BpkColorAnimationEntry& anim) {
                    auto readTrack = [](const uint8_t* tp) {
                        auto tr = gcesfa::formats::J3dKeyTrack::FromBE(tp);
                        return gcesfa::formats::BpkComponentTrack{tr.count, tr.index, tr.tangentMode};
                    };
                    anim.red = readTrack(ep);
                    anim.green = readTrack(ep + 6);
                    anim.blue = readTrack(ep + 12);
                    anim.alpha = readTrack(ep + 18);
                });

            gcesfa::utils::ReadBEU16Array(block.data.data(), block.data.size(), bpk->pak1.matIdOff, bpk->pak1.updateMatNum, bpk->materialIds);

            gcesfa::utils::ReadBES16Array(block.data.data(), block.data.size(), bpk->pak1.rValOff, bpk->pak1.rCount, bpk->rValues);
            gcesfa::utils::ReadBES16Array(block.data.data(), block.data.size(), bpk->pak1.gValOff, bpk->pak1.gCount, bpk->gValues);
            gcesfa::utils::ReadBES16Array(block.data.data(), block.data.size(), bpk->pak1.bValOff, bpk->pak1.bCount, bpk->bValues);
            gcesfa::utils::ReadBES16Array(block.data.data(), block.data.size(), bpk->pak1.aValOff, bpk->pak1.aCount, bpk->aValues);
        }

        bpk->blocks.push_back(std::move(block));
        currentOffset += block.size;
    }

    return bpk;
}

void ExportBpk(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto bpk = std::static_pointer_cast<gcesfa::formats::BpkFile>(asset);
    bool swapToLE = (writer.GetEndianness() != esfa::bit::Endianness::Big);

    // 1. Compute aligned block sizes
    uint32_t totalFileSize = 32;
    std::vector<uint32_t> alignedBlockSizes;
    alignedBlockSizes.reserve(bpk->blocks.size());

    for (const auto& block : bpk->blocks) {
        uint32_t blockSize = 8 + static_cast<uint32_t>(block.data.size());
        if (blockSize % 32 != 0) {
            blockSize += (32 - (blockSize % 32));
        }
        alignedBlockSizes.push_back(blockSize);
        totalFileSize += blockSize;
    }

    // 2. Write File Header (32 bytes)
    gcesfa::utils::WriteFourCC(writer, bpk->header.magic1);
    gcesfa::utils::WriteFourCC(writer, bpk->header.magic2);
    writer.Write(totalFileSize);
    writer.Write(static_cast<uint32_t>(bpk->blocks.size()));
    for (size_t i = 0; i < 16; ++i) {
        writer.Write(bpk->header.svnRevision[i]);
    }

    // 3. Write Blocks
    for (size_t i = 0; i < bpk->blocks.size(); ++i) {
        auto block = bpk->blocks[i];
        uint32_t alignedSize = alignedBlockSizes[i];

        gcesfa::utils::WriteFourCC(writer, block.tag);
        writer.Write(alignedSize);

        if (!block.data.empty()) {
            if (swapToLE && block.tag == 0x50414B31) {
                gcesfa::formats::SwapPAK1(block.data.data(), static_cast<uint32_t>(block.data.size()));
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

void RegisterBpk(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bpk", ParseBpk);
    registry.RegisterWriter("bpk", ExportBpk);
    registry.RegisterReader("bpk1", ParseBpk);
    registry.RegisterWriter("bpk1", ExportBpk);
    registry.RegisterReader("bpk0", ParseBpk);
    registry.RegisterWriter("bpk0", ExportBpk);
}

} // namespace gcesfa::formats
