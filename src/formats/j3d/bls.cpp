/**
 * @file bls.cpp
 *
 * Parser and exporter for Nintendo J3D BLS cluster deformation format.
 *
 * References:
 *  - https://mkdd.org/wiki/BLS_(File_Format)
 *  - JSystem J3DGraphLoader (J3DClusterLoader.h, J3DSkinDeform.h)
 */

#include "gcesfa/formats/j3d/bls.hpp"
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

constexpr uint32_t kTagCls1 = 0x434C5331u;
constexpr uint32_t kTagClf1 = 0x434C4631u;
constexpr uint32_t kBlsBlockHeaderSize = 8u;

struct Cls1Swapper
{
    uint8_t* data;
    uint32_t size;
    std::vector<uint32_t> swappedIndexArrays;

    bool InRange(uint32_t index, uint32_t length) const
    {
        return index <= size && length <= size - index;
    }

    bool Resolve(uint32_t blockOffset, uint32_t length, uint32_t* outIndex) const
    {
        if (blockOffset == 0 || blockOffset == 0xFFFFFFFFu) return false;
        if (blockOffset < kBlsBlockHeaderSize) return false;
        const uint32_t index = blockOffset - kBlsBlockHeaderSize;
        if (!InRange(index, length)) return false;
        *outIndex = index;
        return true;
    }

    uint16_t PeekU16(uint32_t index) const
    {
        uint16_t v;
        std::memcpy(&v, data + index, sizeof(v));
        return gcesfa::utils::Swap16(v);
    }

    uint32_t PeekU32(uint32_t index) const
    {
        uint32_t v;
        std::memcpy(&v, data + index, sizeof(v));
        return gcesfa::utils::Swap32(v);
    }

    void SwapU16(uint32_t index)
    {
        uint16_t v;
        std::memcpy(&v, data + index, sizeof(v));
        v = gcesfa::utils::Swap16(v);
        std::memcpy(data + index, &v, sizeof(v));
    }

    void SwapU32(uint32_t index)
    {
        uint32_t v;
        std::memcpy(&v, data + index, sizeof(v));
        v = gcesfa::utils::Swap32(v);
        std::memcpy(data + index, &v, sizeof(v));
    }

    void SwapU16Array(uint32_t blockOffset, uint32_t count)
    {
        uint32_t index = 0;
        if (count == 0 || !Resolve(blockOffset, count * 2u, &index)) return;
        if (std::find(swappedIndexArrays.begin(), swappedIndexArrays.end(), index) !=
            swappedIndexArrays.end())
        {
            return;
        }
        swappedIndexArrays.push_back(index);
        for (uint32_t i = 0; i < count; ++i) SwapU16(index + i * 2u);
    }

    void SwapU32Array(uint32_t blockOffset, uint32_t count)
    {
        uint32_t index = 0;
        if (count == 0 || !Resolve(blockOffset, count * 4u, &index)) return;
        for (uint32_t i = 0; i < count; ++i) SwapU32(index + i * 4u);
    }

    void SwapNameTable(uint32_t blockOffset)
    {
        uint32_t index = 0;
        if (!Resolve(blockOffset, 4u, &index)) return;
        gcesfa::utils::SwapResNTAB(data + index, size - index);
    }

    void Run()
    {
        if (size < 0x28) return;

        const uint16_t clusterNum = PeekU16(0x00);
        const uint16_t clusterKeyNum = PeekU16(0x02);
        const uint16_t clusterVertexNum = PeekU16(0x04);
        const uint16_t vtxPosNum = PeekU16(0x06);
        const uint16_t vtxNrmNum = PeekU16(0x08);

        const uint32_t clusterOff = PeekU32(0x0C);
        const uint32_t clusterKeyOff = PeekU32(0x10);
        const uint32_t clusterVertexOff = PeekU32(0x14);
        const uint32_t vtxPosOff = PeekU32(0x18);
        const uint32_t vtxNrmOff = PeekU32(0x1C);
        const uint32_t clusterNameOff = PeekU32(0x20);
        const uint32_t clusterKeyNameOff = PeekU32(0x24);

        for (uint32_t i = 0x00; i <= 0x0A; i += 2) SwapU16(i);
        for (uint32_t i = 0x0C; i <= 0x24; i += 4) SwapU32(i);

        uint32_t base = 0;
        if (Resolve(clusterOff, clusterNum * 0x24u, &base))
        {
            for (uint32_t i = 0; i < clusterNum; ++i)
            {
                const uint32_t entry = base + i * 0x24u;
                const uint16_t posNum = PeekU16(entry + 0x12);
                const uint32_t indexOff = PeekU32(entry + 0x18);

                SwapU32(entry + 0x00);
                SwapU32(entry + 0x04);
                SwapU32(entry + 0x08);
                SwapU16(entry + 0x10);
                SwapU16(entry + 0x12);
                SwapU16(entry + 0x14);
                SwapU16(entry + 0x16);
                SwapU32(entry + 0x18);
                SwapU32(entry + 0x1C);
                SwapU32(entry + 0x20);

                SwapU16Array(indexOff, posNum);
            }
        }

        if (Resolve(clusterKeyOff, clusterKeyNum * 0x0Cu, &base))
        {
            for (uint32_t i = 0; i < clusterKeyNum; ++i)
            {
                const uint32_t entry = base + i * 0x0Cu;
                const uint16_t posNum = PeekU16(entry + 0x00);
                const uint16_t nrmNum = PeekU16(entry + 0x02);
                const uint32_t posIndexOff = PeekU32(entry + 0x04);
                const uint32_t nrmIndexOff = PeekU32(entry + 0x08);

                SwapU16(entry + 0x00);
                SwapU16(entry + 0x02);
                SwapU32(entry + 0x04);
                SwapU32(entry + 0x08);

                SwapU16Array(posIndexOff, posNum);
                SwapU16Array(nrmIndexOff, nrmNum);
            }
        }

        if (Resolve(clusterVertexOff, clusterVertexNum * 0x0Cu, &base))
        {
            for (uint32_t i = 0; i < clusterVertexNum; ++i)
            {
                const uint32_t entry = base + i * 0x0Cu;
                const uint16_t num = PeekU16(entry + 0x00);
                const uint32_t aOff = PeekU32(entry + 0x04);
                const uint32_t bOff = PeekU32(entry + 0x08);

                SwapU16(entry + 0x00);
                SwapU32(entry + 0x04);
                SwapU32(entry + 0x08);

                SwapU16Array(aOff, num);
                SwapU16Array(bOff, num);
            }
        }

        SwapU32Array(vtxPosOff, static_cast<uint32_t>(vtxPosNum) * 3u);
        SwapU32Array(vtxNrmOff, static_cast<uint32_t>(vtxNrmNum) * 3u);

        SwapNameTable(clusterNameOff);
        SwapNameTable(clusterKeyNameOff);
    }
};

void SwapCLS1(uint8_t* payload, uint32_t payloadSize)
{
    if (payload == nullptr || payloadSize == 0) return;
    Cls1Swapper swapper;
    swapper.data = payload;
    swapper.size = payloadSize;
    swapper.Run();
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseBls(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 32) {
        throw std::runtime_error("BLS file size too small for header (minimum 32 bytes)");
    }

    auto bls = std::make_shared<gcesfa::formats::BlsFile>();

    // 1. Read File Header (32 bytes)
    bls->header.magic1 = reader.ReadUInt32();
    bls->header.magic2 = reader.ReadUInt32();
    bls->header.fileSize = reader.ReadUInt32();
    bls->header.blockNum = reader.ReadUInt32();

    if (bls->header.magic1 != 0x4A334431 && bls->header.magic1 != 0x4A334432) { // 'J3D1' / 'J3D2'
        throw std::runtime_error(
            "ParseBls: Invalid magic1 " + gcesfa::utils::FormatFourCC(bls->header.magic1) +
            ", expected 'J3D1' / 'J3D2'");
    }

    for (size_t i = 0; i < 16; ++i) {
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

        if (block.tag == 0x434C5331 && block.data.size() >= 0x28) { // 'CLS1'
            const uint8_t* p = block.data.data();
            bls->cls1.tag = block.tag;
            bls->cls1.size = block.size;
            bls->cls1.clusterNum = gcesfa::utils::ReadBE16(p + 0x00);
            bls->cls1.clusterKeyNum = gcesfa::utils::ReadBE16(p + 0x02);
            bls->cls1.normalBlendCount = gcesfa::utils::ReadBE16(p + 0x04);
            bls->cls1.vtxPosNum = gcesfa::utils::ReadBE16(p + 0x06);
            bls->cls1.vtxNrmNum = gcesfa::utils::ReadBE16(p + 0x08);
            bls->cls1.padding = gcesfa::utils::ReadBE16(p + 0x0A);
            bls->cls1.clusterOff = gcesfa::utils::ReadBE32(p + 0x0C);
            bls->cls1.clusterKeyOff = gcesfa::utils::ReadBE32(p + 0x10);
            bls->cls1.normalBlendOff = gcesfa::utils::ReadBE32(p + 0x14);
            bls->cls1.vtxPosOff = gcesfa::utils::ReadBE32(p + 0x18);
            bls->cls1.vtxNrmOff = gcesfa::utils::ReadBE32(p + 0x1C);
            bls->cls1.clusterNameOff = gcesfa::utils::ReadBE32(p + 0x20);
            bls->cls1.clusterKeyNameOff = gcesfa::utils::ReadBE32(p + 0x24);

            gcesfa::utils::ReadBEStructArray(block.data.data(), block.data.size(), bls->cls1.clusterOff, bls->cls1.clusterNum, 0x24, bls->clusters,
                [](const uint8_t* cp, gcesfa::formats::BlsCluster& cluster) {
                    cluster.maxBlendAngle = gcesfa::utils::ReadBEFloat(cp);
                    cluster.minBlendAngle = gcesfa::utils::ReadBEFloat(cp + 4);
                    cluster.clusterKeyAddress = gcesfa::utils::ReadBE32(cp + 8);
                    cluster.flag = cp[0x0C];
                    cluster.padding[0] = cp[0x0D];
                    cluster.padding[1] = cp[0x0E];
                    cluster.padding[2] = cp[0x0F];
                    cluster.clusterKeyCount = gcesfa::utils::ReadBE16(cp + 0x10);
                    cluster.vtxPosCount = gcesfa::utils::ReadBE16(cp + 0x12);
                    cluster.vtxNrmCount = gcesfa::utils::ReadBE16(cp + 0x14);
                    cluster.normalBlendCount = gcesfa::utils::ReadBE16(cp + 0x16);
                    cluster.vtxPosIndexOff = gcesfa::utils::ReadBE32(cp + 0x18);
                    cluster.normalBlendOff = gcesfa::utils::ReadBE32(cp + 0x1C);
                    cluster.deformerOff = gcesfa::utils::ReadBE32(cp + 0x20);
                });

            gcesfa::utils::ReadBEStructArray(block.data.data(), block.data.size(), bls->cls1.clusterKeyOff, bls->cls1.clusterKeyNum, 0x0C, bls->clusterKeys,
                [](const uint8_t* kp, gcesfa::formats::BlsClusterKey& key) {
                    key.vtxPosCount = gcesfa::utils::ReadBE16(kp);
                    key.vtxNrmCount = gcesfa::utils::ReadBE16(kp + 2);
                    key.vtxPosIndexOff = gcesfa::utils::ReadBE32(kp + 4);
                    key.vtxNrmIndexOff = gcesfa::utils::ReadBE32(kp + 8);
                });

            gcesfa::utils::ReadBEStructArray(block.data.data(), block.data.size(), bls->cls1.normalBlendOff, bls->cls1.normalBlendCount, 0x0C, bls->normalBlends,
                [](const uint8_t* bp, gcesfa::formats::BlsNormalBlend& blend) {
                    blend.vtxNrmCount = gcesfa::utils::ReadBE16(bp);
                    blend.padding = gcesfa::utils::ReadBE16(bp + 2);
                    blend.srcVtxNrmIndexOff = gcesfa::utils::ReadBE32(bp + 4);
                    blend.dstVtxNrmIndexOff = gcesfa::utils::ReadBE32(bp + 8);
                });

            gcesfa::utils::ReadBEStructArray(block.data.data(), block.data.size(), bls->cls1.vtxPosOff, bls->cls1.vtxPosNum, 0x0C, bls->vtxPositions,
                [](const uint8_t* pp, gcesfa::formats::BlsVertexPosition& pos) {
                    pos.x = gcesfa::utils::ReadBEFloat(pp);
                    pos.y = gcesfa::utils::ReadBEFloat(pp + 4);
                    pos.z = gcesfa::utils::ReadBEFloat(pp + 8);
                });

            gcesfa::utils::ReadBEStructArray(block.data.data(), block.data.size(), bls->cls1.vtxNrmOff, bls->cls1.vtxNrmNum, 0x0C, bls->vtxNormals,
                [](const uint8_t* np, gcesfa::formats::BlsVertexPosition& nrm) {
                    nrm.x = gcesfa::utils::ReadBEFloat(np);
                    nrm.y = gcesfa::utils::ReadBEFloat(np + 4);
                    nrm.z = gcesfa::utils::ReadBEFloat(np + 8);
                });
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
    for (size_t i = 0; i < 16; ++i) {
        writer.Write(bls->header.svnRevision[i]);
    }

    // 3. Write Blocks
    for (size_t i = 0; i < bls->blocks.size(); ++i) {
        auto block = bls->blocks[i];
        uint32_t alignedSize = alignedBlockSizes[i];

        gcesfa::utils::WriteFourCC(writer, block.tag);
        writer.Write(alignedSize);

        if (!block.data.empty()) {
            if (swapToLE && block.tag == kTagClf1) {
                gcesfa::formats::SwapCLF1(block.data.data(), static_cast<uint32_t>(block.data.size()));
            } else if (swapToLE && block.tag == kTagCls1) {
                SwapCLS1(block.data.data(), static_cast<uint32_t>(block.data.size()));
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
