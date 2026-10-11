/**
 * @file jpc.cpp
 *
 * Parser and exporter for Nintendo JSystem JPC particle container and JPA particle formats.
 *
 * References:
 *  - https://github.com/LagoLunatic/GCFT
 *  - JSystem JParticle (JPAResourceLoader.h, JPAResourceManager.h, JPATexture.h)
 */

#include "gcesfa/formats/effects/jpc.hpp"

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
#include "gcesfa/utils/error_utils.hpp"
#include "gcesfa/utils/writer_utils.hpp"

namespace {

using gcesfa::utils::WriteFourCC;
using gcesfa::utils::Align32;

constexpr size_t kJpaBlockHeaderSize = 0x08;
constexpr size_t kResTimgSize = 0x20;

constexpr uint32_t kTagBem1 = 0x42454D31u;
constexpr uint32_t kTagBsp1 = 0x42535031u;
constexpr uint32_t kTagEsp1 = 0x45535031u;
constexpr uint32_t kTagSsp1 = 0x53535031u;
constexpr uint32_t kTagEtx1 = 0x45545831u;
constexpr uint32_t kTagFld1 = 0x464C4431u;
constexpr uint32_t kTagKfa1 = 0x4B464131u;
constexpr uint32_t kTagTdb1 = 0x54444231u;

constexpr uint32_t kBaseShapeTexCrdAnm = 0x01000000u;
constexpr uint8_t kBaseShapePrmAnm = 0x02u;
constexpr uint8_t kBaseShapeEnvAnm = 0x08u;

class JpaBlockSwapper
{
public:
    JpaBlockSwapper(uint8_t* payload, size_t payloadSize, uint8_t texIdxNum)
        : mData(payload), mSize(payloadSize), mTexIdxNum(texIdxNum)
    {
    }

    void Run(uint32_t tag)
    {
        switch (tag)
        {
        case kTagBem1: SwapDynamics(); break;
        case kTagBsp1: SwapBaseShape(); break;
        case kTagEsp1: SwapExtraShape(); break;
        case kTagSsp1: SwapChildShape(); break;
        case kTagEtx1: SwapExTexShape(); break;
        case kTagFld1: SwapField(); break;
        case kTagKfa1: SwapKey(); break;
        case kTagTdb1: SwapTextureIndex(); break;
        default: break;
        }
    }

private:
    bool Fits(size_t offset, size_t length) const
    {
        if (offset < kJpaBlockHeaderSize) return false;
        const size_t index = offset - kJpaBlockHeaderSize;
        if (index > mSize) return false;
        return length <= mSize - index;
    }

    uint8_t PeekU8(size_t offset) const
    {
        return mData[offset - kJpaBlockHeaderSize];
    }

    uint16_t PeekU16(size_t offset) const
    {
        const size_t i = offset - kJpaBlockHeaderSize;
        return static_cast<uint16_t>((static_cast<uint32_t>(mData[i]) << 8) | mData[i + 1]);
    }

    uint32_t PeekU32(size_t offset) const
    {
        const size_t i = offset - kJpaBlockHeaderSize;
        return (static_cast<uint32_t>(mData[i + 0]) << 24) |
               (static_cast<uint32_t>(mData[i + 1]) << 16) |
               (static_cast<uint32_t>(mData[i + 2]) << 8) |
                static_cast<uint32_t>(mData[i + 3]);
    }

    void SwapU32(size_t offset)
    {
        if (!Fits(offset, 4)) return;
        const size_t i = offset - kJpaBlockHeaderSize;
        std::swap(mData[i + 0], mData[i + 3]);
        std::swap(mData[i + 1], mData[i + 2]);
    }

    void SwapU16(size_t offset)
    {
        if (!Fits(offset, 2)) return;
        const size_t i = offset - kJpaBlockHeaderSize;
        std::swap(mData[i + 0], mData[i + 1]);
    }

    void SwapU32Count(size_t offset, size_t count)
    {
        for (size_t i = 0; i < count; ++i) SwapU32(offset + i * 4);
    }

    void SwapU16Count(size_t offset, size_t count)
    {
        for (size_t i = 0; i < count; ++i) SwapU16(offset + i * 2);
    }

    void SwapColorAnimTable(size_t offset, uint8_t keyNum)
    {
        if (!Fits(offset, static_cast<size_t>(keyNum) * 6)) return;
        for (uint8_t i = 0; i < keyNum; ++i) SwapU16(offset + static_cast<size_t>(i) * 6);
    }

    void SwapDynamics()
    {
        if (!Fits(0x08, 0x74)) return;

        SwapU32(0x08);
        SwapU32(0x0C);
        SwapU32Count(0x10, 22);
        SwapU16Count(0x68, 8);
    }

    void SwapBaseShape()
    {
        if (!Fits(0x08, 0x2C)) return;

        const uint32_t flags = PeekU32(0x08);
        const uint16_t prmAnmOffset = PeekU16(0x0C);
        const uint16_t envAnmOffset = PeekU16(0x0E);
        const uint8_t colorFlags = PeekU8(0x21);
        const uint8_t prmAnmKeyNum = PeekU8(0x22);
        const uint8_t envAnmKeyNum = PeekU8(0x23);

        SwapU32(0x08);
        SwapU16(0x0C);
        SwapU16(0x0E);
        SwapU32(0x10);
        SwapU32(0x14);
        SwapU16(0x18);
        SwapU16(0x24);

        if ((flags & kBaseShapeTexCrdAnm) != 0)
        {
            SwapU32Count(0x34, 10);
        }

        if ((colorFlags & kBaseShapePrmAnm) != 0)
        {
            SwapColorAnimTable(prmAnmOffset, prmAnmKeyNum);
        }

        if ((colorFlags & kBaseShapeEnvAnm) != 0)
        {
            SwapColorAnimTable(envAnmOffset, envAnmKeyNum);
        }
    }

    void SwapExtraShape()
    {
        if (!Fits(0x08, 0x58)) return;

        SwapU32(0x08);
        SwapU32Count(0x0C, 7);
        SwapU16(0x28);
        SwapU16(0x2A);
        SwapU32Count(0x2C, 13);
    }

    void SwapChildShape()
    {
        if (!Fits(0x08, 0x40)) return;

        SwapU32(0x08);
        SwapU32Count(0x0C, 10);
        SwapU32(0x3C);
        SwapU16(0x40);
        SwapU16(0x42);
        SwapU16(0x46);
    }

    void SwapExTexShape()
    {
        if (!Fits(0x08, 0x20)) return;

        SwapU32(0x08);
        SwapU32Count(0x0C, 6);
    }

    void SwapField()
    {
        if (!Fits(0x08, 0x3C)) return;

        SwapU32(0x08);
        SwapU32Count(0x0C, 13);
    }

    void SwapKey()
    {
        if (!Fits(0x08, 0x04)) return;

        const size_t keyCount = static_cast<size_t>(PeekU8(0x09)) * 4;
        if (!Fits(0x0C, keyCount * 4)) return;

        SwapU32Count(0x0C, keyCount);
    }

    void SwapTextureIndex()
    {
        if (!Fits(0x08, static_cast<size_t>(mTexIdxNum) * 2)) return;

        SwapU16Count(0x08, mTexIdxNum);
    }

    uint8_t* mData;
    size_t mSize;
    uint8_t mTexIdxNum;
};

void SwapJpaBlockInPlace(uint32_t tag, uint8_t* payload, size_t payloadSize, uint8_t texIdxNum)
{
    if (payload == nullptr || payloadSize == 0) return;
    JpaBlockSwapper(payload, payloadSize, texIdxNum).Run(tag);
}

void SwapResTimgInPlace(uint8_t* data, size_t size)
{
    if (data == nullptr || size < kResTimgSize) return;

    std::swap(data[0x02], data[0x03]);
    std::swap(data[0x04], data[0x05]);
    std::swap(data[0x0A], data[0x0B]);
    std::swap(data[0x0C], data[0x0F]);
    std::swap(data[0x0D], data[0x0E]);
    std::swap(data[0x1A], data[0x1B]);
    std::swap(data[0x1C], data[0x1F]);
    std::swap(data[0x1D], data[0x1E]);
}


std::shared_ptr<esfa::interface::ParsedAsset> ParseJpc(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    const bool inputBigEndian = reader.GetEndianness() == esfa::bit::Endianness::Big;

    if (meta.size < 16) {
        throw std::runtime_error("JPC file size too small for header");
    }

    auto jpc = std::make_shared<gcesfa::formats::JpcFile>();

    // 1. Read Header
    jpc->magic = reader.ReadUInt32();
    if (jpc->magic != 0x4A504143 && jpc->magic != 0x4A50414E && jpc->magic != 0x4A504331) { // 'JPAC', 'JPAN', 'JPC1'
        throw std::runtime_error("ParseJpc: Invalid header signature, expected 'JPAC'/'JPAN'/'JPC1', got " +
                                 gcesfa::utils::FormatFourCC(jpc->magic));
    }
    jpc->version = reader.ReadUInt32();
    uint16_t numParticles = reader.ReadUInt16();
    uint16_t numTextures = reader.ReadUInt16();
    uint32_t texOffset = reader.ReadUInt32();

    const bool isV1 = (jpc->version == 0x312D3030u); // '1-00'
    uint32_t currentOffset = isV1 ? 32 : 16;
    if (isV1) {
        // In JPAC1-00, header is 32 bytes (skip remaining 16 bytes of header)
        reader.Seek(32, esfa::stream::SeekOffsetType::Start);
    }

    // 2. Read Particles
    jpc->particles.reserve(numParticles);
    for (uint16_t p = 0; p < numParticles; ++p) {
        gcesfa::formats::JpaResource res;
        if (isV1) {
            // Read 0x20-byte JEFF header
            res.rawHeader.resize(0x20);
            reader.Read(reinterpret_cast<char*>(res.rawHeader.data()), 0x20);

            // In JEFFjpa1:
            // 0x00..0x03: 'JEFF'
            // 0x04..0x07: 'jpa1'
            // 0x08..0x0B: flags / padding
            // 0x0C..0x0F: numBlocks (u32)
            // 0x10..0x11: resourceId (u16)
            res.numBlocks = static_cast<uint16_t>((static_cast<uint16_t>(res.rawHeader[0x0E]) << 8) | static_cast<uint16_t>(res.rawHeader[0x0F]));
            res.resourceId = static_cast<uint16_t>((static_cast<uint16_t>(res.rawHeader[0x10]) << 8) | static_cast<uint16_t>(res.rawHeader[0x11]));
            res.tdb1Num = 1; // default for V1
            currentOffset += 0x20;
        } else {
            res.resourceId = reader.ReadUInt16();
            res.numBlocks = reader.ReadUInt16();
            res.fieldBlockNum = reader.ReadUByte();
            res.keyBlockNum = reader.ReadUByte();
            res.tdb1Num = reader.ReadUByte();
            res.padding = reader.ReadUByte();
            currentOffset += 8;
        }

        res.blocks.reserve(res.numBlocks);
        for (uint16_t b = 0; b < res.numBlocks; ++b) {
            gcesfa::formats::JpaBlock block;
            block.tag = reader.ReadUInt32();
            block.size = reader.ReadUInt32();

            uint32_t payloadSize = 0;
            if (block.size >= 8) {
                payloadSize = block.size - 8;
            }

            block.data.resize(payloadSize);
            if (payloadSize > 0) {
                reader.Read(reinterpret_cast<char*>(block.data.data()), static_cast<int32_t>(payloadSize));
                if (inputBigEndian) SwapJpaBlockInPlace(block.tag, block.data.data(), payloadSize, res.tdb1Num);
            }
            currentOffset += block.size;
            res.blocks.push_back(std::move(block));
        }

        jpc->particles.push_back(std::move(res));
    }

    // 3. Read Textures
    if (isV1) {
        // In JPAC1-00, textures follow immediately after particles (or texOffset if specified)
        if (texOffset == 0) {
            texOffset = currentOffset;
        }
    }

    if (texOffset > 0 && texOffset < meta.size && numTextures > 0) {
        reader.Seek(texOffset, esfa::stream::SeekOffsetType::Start);
        jpc->textures.reserve(numTextures);

        for (uint16_t t = 0; t < numTextures; ++t) {
            gcesfa::formats::JpcTexture tex;
            tex.tag = reader.ReadUInt32();
            tex.size = reader.ReadUInt32();
            tex.flags = reader.ReadUInt32();

            char nameBuf[21] = {0};
            reader.Read(nameBuf, 20);
            nameBuf[20] = '\0';
            tex.name = nameBuf;

            uint32_t payloadSize = 0;
            if (tex.size >= 32) {
                payloadSize = tex.size - 32;
            }

            tex.data.resize(payloadSize);
            if (payloadSize > 0) {
                reader.Read(reinterpret_cast<char*>(tex.data.data()), static_cast<int32_t>(payloadSize));
                if (inputBigEndian) SwapResTimgInPlace(tex.data.data(), payloadSize);
            }

            jpc->textures.push_back(std::move(tex));
        }
    }

    return jpc;
}


void ExportJpc(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto jpc = std::static_pointer_cast<gcesfa::formats::JpcFile>(asset);
    const bool isV1 = (jpc->version == 0x312D3030u); // '1-00'

    // 1. Calculate Particle Section Size
    uint32_t particleBytes = isV1 ? 32 : 16; // Header size
    for (const auto& res : jpc->particles) {
        particleBytes += isV1 ? 32 : 8; // JPA resource header
        for (const auto& block : res.blocks) {
            particleBytes += 8 + static_cast<uint32_t>(block.data.size());
        }
    }

    uint32_t texOffset = isV1 ? 0 : Align32(particleBytes);

    // 2. Write Header
    WriteFourCC(writer, jpc->magic);
    WriteFourCC(writer, jpc->version);
    writer.Write(static_cast<uint16_t>(jpc->particles.size()));
    writer.Write(static_cast<uint16_t>(jpc->textures.size()));
    writer.Write(texOffset);

    if (isV1) {
        std::vector<char> pad16(16, 0);
        writer.Write(pad16.data(), pad16.size());
    }

    // 3. Write Particles
    for (const auto& res : jpc->particles) {
        if (isV1) {
            if (!res.rawHeader.empty()) {
                writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(res.rawHeader.data())), res.rawHeader.size());
            } else {
                std::vector<char> defHdr(32, 0);
                writer.Write(defHdr.data(), defHdr.size());
            }
        } else {
            writer.Write(res.resourceId);
            writer.Write(static_cast<uint16_t>(res.blocks.size()));
            writer.Write(res.fieldBlockNum);
            writer.Write(res.keyBlockNum);
            writer.Write(res.tdb1Num);
            writer.Write(res.padding);
        }

        for (const auto& block : res.blocks) {
            uint32_t blockSize = 8 + static_cast<uint32_t>(block.data.size());
            WriteFourCC(writer, block.tag);
            writer.Write(blockSize);
            if (!block.data.empty()) {
                writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(block.data.data())), block.data.size());
            }
        }
    }

    // 4. Align if needed
    if (!isV1) {
        uint32_t currentPos = particleBytes;
        if (texOffset > currentPos) {
            std::vector<char> pad(texOffset - currentPos, 0);
            writer.Write(pad.data(), pad.size());
        }
    }

    // 5. Write Textures
    for (const auto& tex : jpc->textures) {
        uint32_t totalSize = 32 + static_cast<uint32_t>(tex.data.size());
        WriteFourCC(writer, tex.tag);
        writer.Write(totalSize);
        writer.Write(tex.flags);

        // 20-byte padded name
        char nameBuf[20] = {0};
        size_t len = std::min(tex.name.size(), static_cast<size_t>(19));
        std::memcpy(nameBuf, tex.name.c_str(), len);
        writer.Write(nameBuf, 20);

        // Texture data payload
        if (!tex.data.empty()) {
            writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(tex.data.data())), tex.data.size());
        }
    }
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseJpa(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 8) {
        throw std::runtime_error("JPA file size too small for header");
    }

    auto jpa = std::make_shared<gcesfa::formats::JpaFile>();
    auto& res = jpa->resource;

    res.resourceId = reader.ReadUInt16();
    res.numBlocks = reader.ReadUInt16();
    res.fieldBlockNum = reader.ReadUByte();
    res.keyBlockNum = reader.ReadUByte();
    res.tdb1Num = reader.ReadUByte();
    res.padding = reader.ReadUByte();

    res.blocks.reserve(res.numBlocks);
    for (uint16_t b = 0; b < res.numBlocks; ++b) {
        gcesfa::formats::JpaBlock block;
        block.tag = reader.ReadUInt32();
        block.size = reader.ReadUInt32();

        uint32_t payloadSize = 0;
        if (block.size >= 8) {
            payloadSize = block.size - 8;
        }

        block.data.resize(payloadSize);
        if (payloadSize > 0) {
            reader.Read(reinterpret_cast<char*>(block.data.data()), static_cast<int32_t>(payloadSize));
            SwapJpaBlockInPlace(block.tag, block.data.data(), payloadSize, res.tdb1Num);
        }
        res.blocks.push_back(std::move(block));
    }

    return jpa;
}

void ExportJpa(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto jpa = std::static_pointer_cast<gcesfa::formats::JpaFile>(asset);
    const auto& res = jpa->resource;

    writer.Write(res.resourceId);
    writer.Write(static_cast<uint16_t>(res.blocks.size()));
    writer.Write(res.fieldBlockNum);
    writer.Write(res.keyBlockNum);
    writer.Write(res.tdb1Num);
    writer.Write(res.padding);

    for (const auto& block : res.blocks) {
        uint32_t blockSize = 8 + static_cast<uint32_t>(block.data.size());
        WriteFourCC(writer, block.tag);
        writer.Write(blockSize);
        if (!block.data.empty()) {
            writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(block.data.data())), block.data.size());
        }
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterJpc(esfa::interface::Registry& registry)
{
    registry.RegisterReader("jpc", ParseJpc);
    registry.RegisterWriter("jpc", ExportJpc);
}

void RegisterJpa(esfa::interface::Registry& registry)
{
    registry.RegisterReader("jpa", ParseJpa);
    registry.RegisterWriter("jpa", ExportJpa);
}

} // namespace gcesfa::formats
