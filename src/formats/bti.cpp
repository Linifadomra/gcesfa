/**
 * @file bti.cpp
 *
 * Reader/writer for the .bti image format.
 */

#include <algorithm>
#include <any>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>

#include "gcesfa/formats/bti.hpp"

#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/interface/registry.hpp"

namespace {

struct BlockInfo
{
    uint32_t blockWidth;
    uint32_t blockHeight;
    uint32_t blockSize;
};

const BlockInfo* GetBlockInfo(uint8_t imageFormat)
{
    static const std::unordered_map<uint8_t, BlockInfo> table = {
        {0x00, {8, 8, 32}},
        {0x01, {8, 4, 32}},
        {0x02, {8, 4, 32}},
        {0x03, {4, 4, 32}},
        {0x04, {4, 4, 32}},
        {0x05, {4, 4, 32}},
        {0x06, {4, 4, 64}},
        {0x08, {8, 8, 32}},
        {0x09, {8, 4, 32}},
        {0x0A, {4, 4, 32}},
        {0x0E, {8, 8, 32}},
    };

    auto it = table.find(imageFormat);
    if (it == table.end())
    {
        throw std::runtime_error(
            "ParseBti: unknown or unsupported image format " +
            std::to_string(static_cast<int>(imageFormat)));
    }
    return &it->second;
}

std::size_t ComputeImageDataSize(uint16_t width, uint16_t height, uint8_t imageFormat, uint8_t imageCount)
{
    const BlockInfo* block = GetBlockInfo(imageFormat);

    std::size_t total = 0;
    uint32_t levelWidth = width;
    uint32_t levelHeight = height;

    for (uint8_t level = 0; level < imageCount; ++level)
    {
        uint32_t blocksWide = (levelWidth + block->blockWidth - 1) / block->blockWidth;
        uint32_t blocksHigh = (levelHeight + block->blockHeight - 1) / block->blockHeight;
        total += static_cast<std::size_t>(blocksWide) * blocksHigh * block->blockSize;

        levelWidth = std::max<uint32_t>(1, levelWidth / 2);
        levelHeight = std::max<uint32_t>(1, levelHeight / 2);
    }

    return total;
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseBti(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto bti = std::make_shared<gcesfa::formats::BtiImage>();

    bti->fileBacking.resize(meta.size);
    if (!bti->fileBacking.empty())
    {
        reader.Read(
            reinterpret_cast<char*>(bti->fileBacking.data()),
            static_cast<int32_t>(bti->fileBacking.size()));
    }
    reader.Seek(0, esfa::stream::SeekOffsetType::Start);

    bti->imageFormat       = reader.ReadUByte();
    bti->alphaEnabled      = reader.ReadUByte();
    bti->width             = reader.ReadUInt16();
    bti->height             = reader.ReadUInt16();
    bti->wrapS             = reader.ReadUByte();
    bti->wrapT             = reader.ReadUByte();
    bti->paletteEnabled    = reader.ReadUByte();
    bti->paletteFormat     = reader.ReadUByte();
    bti->paletteNumEntries = reader.ReadUInt16();
    bti->paletteOffset     = reader.ReadUInt32();
    bti->mipmapEnabled     = reader.ReadUByte();
    bti->edgeLODEnabled    = reader.ReadUByte();
    bti->biasClampEnabled  = reader.ReadUByte();
    bti->maxAnisotropy     = reader.ReadUByte();
    bti->minFilter         = reader.ReadUByte();
    bti->magFilter         = reader.ReadUByte();
    bti->minLOD            = reader.ReadByte();
    bti->maxLOD            = reader.ReadByte();
    bti->imageCount        = reader.ReadUByte();
    bti->unknown           = reader.ReadUByte();
    bti->lodBias           = reader.ReadInt16();
    bti->dataOffset        = reader.ReadUInt32();

    std::size_t imageDataSize = ComputeImageDataSize(
        bti->width, bti->height, bti->imageFormat, bti->imageCount);

    reader.Seek(static_cast<uint32_t>(bti->dataOffset), esfa::stream::SeekOffsetType::Start);
    bti->imageData.resize(imageDataSize);
    reader.Read(reinterpret_cast<char*>(bti->imageData.data()), static_cast<int32_t>(imageDataSize));

    if (bti->paletteNumEntries > 0)
    {
        reader.Seek(static_cast<uint32_t>(bti->paletteOffset), esfa::stream::SeekOffsetType::Start);
        bti->paletteData.resize(bti->paletteNumEntries);
        for (auto& entry : bti->paletteData)
        {
            entry = reader.ReadUInt16();
        }
    }

    return bti;
}

void ExportBti(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto bti = std::static_pointer_cast<gcesfa::formats::BtiImage>(asset);

    if (!bti->fileBacking.empty())
    {
        writer.Write(
            reinterpret_cast<char*>(bti->fileBacking.data()),
            bti->fileBacking.size());
    }
    writer.Seek(0, esfa::stream::SeekOffsetType::Start);

    writer.Write(bti->imageFormat);
    writer.Write(bti->alphaEnabled);
    writer.Write(bti->width);
    writer.Write(bti->height);
    writer.Write(bti->wrapS);
    writer.Write(bti->wrapT);
    writer.Write(bti->paletteEnabled);
    writer.Write(bti->paletteFormat);
    writer.Write(bti->paletteNumEntries);
    writer.Write(bti->paletteOffset);
    writer.Write(bti->mipmapEnabled);
    writer.Write(bti->edgeLODEnabled);
    writer.Write(bti->biasClampEnabled);
    writer.Write(bti->maxAnisotropy);
    writer.Write(bti->minFilter);
    writer.Write(bti->magFilter);
    writer.Write(bti->minLOD);
    writer.Write(bti->maxLOD);
    writer.Write(bti->imageCount);
    writer.Write(bti->unknown);
    writer.Write(bti->lodBias);
    writer.Write(bti->dataOffset);

    writer.Seek(static_cast<int64_t>(bti->dataOffset), esfa::stream::SeekOffsetType::Start);
    writer.Write(reinterpret_cast<char*>(bti->imageData.data()), bti->imageData.size());

    if (!bti->paletteData.empty())
    {
        writer.Seek(static_cast<int64_t>(bti->paletteOffset), esfa::stream::SeekOffsetType::Start);
        for (uint16_t entry : bti->paletteData)
        {
            writer.Write(entry);
        }
    }
}

} // anonymous namespace

void gcesfa::formats::RegisterBti(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bti", ParseBti);
    registry.RegisterWriter("bti", ExportBti);
}
