/**
 * @file bti.cpp
 *
 * Reader/writer for the .bti image format.
 */

#include <algorithm>
#include <memory>
#include <stdexcept>

#include "gcesfa/formats/j2d/bti.hpp"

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
        char hex[16];
        std::snprintf(hex, sizeof(hex), "0x%02X", imageFormat);
        throw std::runtime_error(
            "ParseBti: unknown or unsupported imageFormat " + std::string(hex) +
            " (decimal " + std::to_string(static_cast<int>(imageFormat)) +
            ", expected one of 0x00..0x06, 0x08..0x0A, 0x0E)");
    }
    return &it->second;
}

size_t ComputeImageDataSize(uint16_t width, uint16_t height, uint8_t imageFormat, uint8_t imageCount)
{
    const BlockInfo* block = GetBlockInfo(imageFormat);

    size_t total = 0;
    uint32_t levelWidth = width;
    uint32_t levelHeight = height;

    for (uint8_t level = 0; level < imageCount; ++level)
    {
        uint32_t blocksWide = (levelWidth + block->blockWidth - 1) / block->blockWidth;
        uint32_t blocksHigh = (levelHeight + block->blockHeight - 1) / block->blockHeight;
        total += static_cast<size_t>(blocksWide) * blocksHigh * block->blockSize;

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

    bti->imageFormat       = reader.ReadUByte();
    bti->alphaSetting      = reader.ReadUByte();
    bti->width             = reader.ReadUInt16();
    bti->height            = reader.ReadUInt16();
    bti->wrapS             = reader.ReadUByte();
    bti->wrapT             = reader.ReadUByte();
    bti->indexTexture      = reader.ReadUByte();
    bti->colorFormat       = reader.ReadUByte();
    bti->paletteNumEntries = reader.ReadUInt16();
    bti->paletteOffset     = reader.ReadUInt32();
    bti->mipmapEnabled     = reader.ReadUByte();
    bti->doEdgeLOD         = reader.ReadUByte();
    bti->biasClamp         = reader.ReadUByte();
    bti->maxAnisotropy     = reader.ReadUByte();
    bti->minFilter         = reader.ReadUByte();
    bti->magFilter         = reader.ReadUByte();
    bti->minLOD            = static_cast<int8_t>(reader.ReadUByte());
    bti->maxLOD            = static_cast<int8_t>(reader.ReadUByte());
    bti->imageCount        = reader.ReadUByte();
    bti->padding           = reader.ReadUByte();
    bti->lodBias           = reader.ReadUInt16();
    bti->dataOffset        = reader.ReadUInt32();

    size_t imageDataSize = ComputeImageDataSize(
        bti->width, bti->height, bti->imageFormat, bti->imageCount);

    const bool headerOnly = meta.size != 0 && static_cast<size_t>(bti->dataOffset) + imageDataSize > meta.size;
    if (!headerOnly)
    {
        reader.Seek(static_cast<uint32_t>(bti->dataOffset), esfa::stream::SeekOffsetType::Start);
        bti->imageData.resize(imageDataSize);
        reader.Read(reinterpret_cast<char*>(bti->imageData.data()), static_cast<int32_t>(imageDataSize));
    }

    const bool paletteMissing = meta.size != 0 &&
        static_cast<size_t>(bti->paletteOffset) + static_cast<size_t>(bti->paletteNumEntries) * 2 > meta.size;
    if (bti->paletteNumEntries > 0 && !paletteMissing)
    {
        reader.Seek(static_cast<uint32_t>(bti->paletteOffset), esfa::stream::SeekOffsetType::Start);
        bti->paletteData.resize(static_cast<size_t>(bti->paletteNumEntries) * 2);
        reader.Read(reinterpret_cast<char*>(bti->paletteData.data()),
                    static_cast<int32_t>(bti->paletteData.size()));
    }

    return bti;
}

void ExportBti(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto bti = std::static_pointer_cast<gcesfa::formats::BtiImage>(asset);

    writer.Write(bti->imageFormat);
    writer.Write(bti->alphaSetting);
    writer.Write(bti->width);
    writer.Write(bti->height);
    writer.Write(bti->wrapS);
    writer.Write(bti->wrapT);
    writer.Write(bti->indexTexture);
    writer.Write(bti->colorFormat);
    writer.Write(bti->paletteNumEntries);
    writer.Write(bti->paletteOffset);
    writer.Write(bti->mipmapEnabled);
    writer.Write(bti->doEdgeLOD);
    writer.Write(bti->biasClamp);
    writer.Write(bti->maxAnisotropy);
    writer.Write(bti->minFilter);
    writer.Write(bti->magFilter);
    writer.Write(static_cast<uint8_t>(bti->minLOD));
    writer.Write(static_cast<uint8_t>(bti->maxLOD));
    writer.Write(bti->imageCount);
    writer.Write(bti->padding);
    writer.Write(bti->lodBias);
    writer.Write(bti->dataOffset);

    writer.Seek(static_cast<int64_t>(bti->dataOffset), esfa::stream::SeekOffsetType::Start);
    writer.Write(reinterpret_cast<char*>(bti->imageData.data()), bti->imageData.size());

    if (!bti->paletteData.empty())
    {
        writer.Seek(static_cast<int64_t>(bti->paletteOffset), esfa::stream::SeekOffsetType::Start);
        writer.Write(reinterpret_cast<char*>(bti->paletteData.data()), bti->paletteData.size());
    }
}

} // anonymous namespace

void gcesfa::formats::RegisterBti(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bti", ParseBti);
    registry.RegisterWriter("bti", ExportBti);
}
