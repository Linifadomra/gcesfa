/**
 * @file bva.cpp
 *
 * Parser and exporter for Nintendo J3D BVA visibility animation format.
 *
 * References:
 *  - https://mkdd.org/wiki/BCA_(File_Format)
 *  - JSystem J3DGraphLoader (J3DAnmLoader.h, J3DAnmVisibilityFull)
 */

#include "gcesfa/formats/j3d/bva.hpp"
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

std::shared_ptr<esfa::interface::ParsedAsset> ParseBva(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 32) {
        throw std::runtime_error("BVA file size too small for header (minimum 32 bytes)");
    }

    auto bva = std::make_shared<gcesfa::formats::BvaFile>();

    // 1. Read File Header (32 bytes)
    bva->header.magic1 = reader.ReadUInt32();
    bva->header.magic2 = reader.ReadUInt32();
    bva->header.fileSize = reader.ReadUInt32();
    bva->header.blockNum = reader.ReadUInt32();

    if (bva->header.magic1 != 0x4A334431 && bva->header.magic1 != 0x4A334432) { // 'J3D1' / 'J3D2'
        throw std::runtime_error(
            "ParseBva: Invalid magic1 " + gcesfa::utils::FormatFourCC(bva->header.magic1) +
            ", expected 'J3D1' / 'J3D2'");
    }

    for (size_t i = 0; i < 16; ++i) {
        bva->header.svnRevision[i] = reader.ReadUByte();
    }

    // 2. Read Blocks
    bva->blocks.reserve(bva->header.blockNum);
    uint32_t currentOffset = 32;

    for (uint32_t i = 0; i < bva->header.blockNum; ++i) {
        if (currentOffset + 8 > meta.size) {
            break;
        }

        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        gcesfa::formats::BvaBlock block;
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

        if (block.tag == 0x56414631 && block.data.size() >= 0x10) { // 'VAF1'
            const uint8_t* p = block.data.data();
            bva->vaf1.tag = block.tag;
            bva->vaf1.size = block.size;
            bva->vaf1.loopMode = p[0];
            bva->vaf1.padding = p[1];
            bva->vaf1.duration = gcesfa::utils::ReadBE16(p + 0x02);
            bva->vaf1.nodeNum = gcesfa::utils::ReadBE16(p + 0x04);
            bva->vaf1.valNum = gcesfa::utils::ReadBE16(p + 0x06);
            bva->vaf1.tableOff = gcesfa::utils::ReadBE32(p + 0x08);
            bva->vaf1.valOff = gcesfa::utils::ReadBE32(p + 0x0C);

            gcesfa::utils::ReadBEStructArray(block.data.data(), block.data.size(), bva->vaf1.tableOff, bva->vaf1.nodeNum, 0x04, bva->tracks,
                [](const uint8_t* tp, gcesfa::formats::BvaTrack& tr) {
                    tr.count = gcesfa::utils::ReadBE16(tp);
                    tr.offset = gcesfa::utils::ReadBE16(tp + 2);
                });

            if (bva->vaf1.valOff >= 8 && bva->vaf1.valNum > 0) {
                uint32_t vOff = bva->vaf1.valOff - 8;
                if (vOff < block.data.size()) {
                    uint32_t count = bva->vaf1.valNum;
                    if (vOff + count > block.data.size()) {
                        count = static_cast<uint32_t>(block.data.size() - vOff);
                    }
                    bva->visibilityStates.assign(block.data.data() + vOff, block.data.data() + vOff + count);
                }
            }
        }

        bva->blocks.push_back(std::move(block));
        currentOffset += block.size;
    }

    return bva;
}

void ExportBva(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto bva = std::static_pointer_cast<gcesfa::formats::BvaFile>(asset);
    bool swapToLE = (writer.GetEndianness() != esfa::bit::Endianness::Big);

    // 1. Compute aligned block sizes
    uint32_t totalFileSize = 32;
    std::vector<uint32_t> alignedBlockSizes;
    alignedBlockSizes.reserve(bva->blocks.size());

    for (const auto& block : bva->blocks) {
        uint32_t blockSize = 8 + static_cast<uint32_t>(block.data.size());
        if (blockSize % 32 != 0) {
            blockSize += (32 - (blockSize % 32));
        }
        alignedBlockSizes.push_back(blockSize);
        totalFileSize += blockSize;
    }

    // 2. Write File Header (32 bytes)
    gcesfa::utils::WriteFourCC(writer, bva->header.magic1);
    gcesfa::utils::WriteFourCC(writer, bva->header.magic2);
    writer.Write(totalFileSize);
    writer.Write(static_cast<uint32_t>(bva->blocks.size()));
    for (size_t i = 0; i < 16; ++i) {
        writer.Write(bva->header.svnRevision[i]);
    }

    // 3. Write Blocks
    for (size_t i = 0; i < bva->blocks.size(); ++i) {
        auto block = bva->blocks[i];
        uint32_t alignedSize = alignedBlockSizes[i];

        gcesfa::utils::WriteFourCC(writer, block.tag);
        writer.Write(alignedSize);

        if (!block.data.empty()) {
            if (swapToLE && block.tag == 0x56414631) {
                gcesfa::formats::SwapVAF1(block.data.data(), static_cast<uint32_t>(block.data.size()));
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

void RegisterBva(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bva", ParseBva);
    registry.RegisterWriter("bva", ExportBva);
    registry.RegisterReader("bva1", ParseBva);
    registry.RegisterWriter("bva1", ExportBva);
    registry.RegisterReader("bva0", ParseBva);
    registry.RegisterWriter("bva0", ExportBva);
}

} // namespace gcesfa::formats
