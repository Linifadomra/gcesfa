/**
 * @file jpc.cpp
 *
 * Parser and exporter for Nintendo JSystem JPC particle container and JPA particle formats.
 *
 * References:
 *  - https://github.com/LagoLunatic/GCFT
 *  - JSystem JParticle (JPAResourceLoader.h, JPAResourceManager.h, JPATexture.h)
 */

#include "gcesfa/formats/jpc.hpp"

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
#include "gcesfa/utils/writer_utils.hpp"

namespace {

using gcesfa::utils::WriteFourCC;

uint32_t Align32(uint32_t val)
{
    if (val % 32 != 0) {
        val += (32 - (val % 32));
    }
    return val;
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseJpc(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 16) {
        throw std::runtime_error("JPC file size too small for header");
    }

    auto jpc = std::make_shared<gcesfa::formats::JpcFile>();

    // 1. Read Header (16 bytes)
    jpc->magic = reader.ReadUInt32();
    jpc->version = reader.ReadUInt32();
    uint16_t numParticles = reader.ReadUInt16();
    uint16_t numTextures = reader.ReadUInt16();
    uint32_t texOffset = reader.ReadUInt32();

    // 2. Read Particles
    jpc->particles.reserve(numParticles);
    for (uint16_t p = 0; p < numParticles; ++p) {
        gcesfa::formats::JpaResource res;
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
            }
            res.blocks.push_back(std::move(block));
        }

        jpc->particles.push_back(std::move(res));
    }

    // 3. Read Textures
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

    writer.SetEndianness(esfa::bit::Endianness::Big);

    // 1. Calculate Particle Section Size
    uint32_t particleBytes = 16; // Header size
    for (const auto& res : jpc->particles) {
        particleBytes += 8; // JPA resource header
        for (const auto& block : res.blocks) {
            particleBytes += 8 + static_cast<uint32_t>(block.data.size());
        }
    }

    uint32_t texOffset = Align32(particleBytes);

    // 2. Write Header (16 bytes)
    WriteFourCC(writer, jpc->magic);
    WriteFourCC(writer, jpc->version);
    writer.Write(static_cast<uint16_t>(jpc->particles.size()));
    writer.Write(static_cast<uint16_t>(jpc->textures.size()));
    writer.Write(texOffset);

    // 3. Write Particles
    for (const auto& res : jpc->particles) {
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
                writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(block.data.data())), static_cast<int32_t>(block.data.size()));
            }
        }
    }

    // 4. Align to 32 bytes for Texture Section
    uint32_t currentPos = particleBytes;
    if (texOffset > currentPos) {
        std::vector<char> pad(texOffset - currentPos, 0);
        writer.Write(pad.data(), static_cast<int32_t>(pad.size()));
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
            writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(tex.data.data())), static_cast<int32_t>(tex.data.size()));
        }
    }
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseJpa(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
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

    writer.SetEndianness(esfa::bit::Endianness::Big);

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
            writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(block.data.data())), static_cast<int32_t>(block.data.size()));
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
