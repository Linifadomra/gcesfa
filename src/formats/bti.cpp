#include <algorithm>
#include <memory>
#include <stdexcept>

#include "gcesfa/formats/bti.hpp"

#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/interface/registry.hpp"

namespace {

constexpr uint32_t kBtiHeaderSize = 0x20;

struct BlockInfo
{
    uint32_t blockWidth;
    uint32_t blockHeight;
    uint32_t blockSize;
};

// Validated against two independent sources (Custom Mario Kart wiki + http://amnoid.de/gc/bti.txt). 
// Formats not listed (0x07, 0x0B-0x0D, 0x0F+) are unknown/unused and GetBlockInfo throws for them.
const BlockInfo* GetBlockInfo(uint8_t imageFormat)
{
    static const std::unordered_map<uint8_t, BlockInfo> table = {
        {0x00, {8, 8, 32}},  // I4
        {0x01, {8, 4, 32}},  // I8
        {0x02, {8, 4, 32}},  // IA4
        {0x03, {4, 4, 32}},  // IA8
        {0x04, {4, 4, 32}},  // RGB565
        {0x05, {4, 4, 32}},  // RGB5A3
        {0x06, {4, 4, 64}},  // RGBA32
        {0x08, {8, 8, 32}},  // C4
        {0x09, {8, 4, 32}},  // C8
        {0x0A, {4, 4, 32}},  // C14X2
        {0x0E, {8, 8, 32}}, // CMPR
    };

    auto it = table.find(imageFormat);
    if (it == table.end())
    {
        throw std::runtime_error(
            "ParseBti: unknown or unsupported imageFormat 0x" +
            std::to_string(static_cast<int>(imageFormat)));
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
    const esfa::interface::AssetMeta& /*meta*/,
    std::any& /*ctx*/)
{
    auto bti = std::make_shared<gcesfa::formats::BtiImage>();

    bti->imageFormat       = reader.ReadUByte();
    bti->unknown1          = reader.ReadUByte();
    bti->width             = reader.ReadUInt16();
    bti->height            = reader.ReadUInt16();
    bti->wrapS             = reader.ReadUByte();
    bti->wrapT             = reader.ReadUByte();
    bti->paletteFormat     = reader.ReadUInt16();
    bti->paletteNumEntries = reader.ReadUInt16();
    bti->paletteOffset     = reader.ReadUInt32();
    bti->unknown2          = reader.ReadUInt32();
    bti->magFilter         = reader.ReadUByte();
    bti->minFilter         = reader.ReadUByte();
    bti->unknown3          = reader.ReadUInt16();
    bti->imageCount        = reader.ReadUByte();
    bti->unknown4          = reader.ReadUByte();
    bti->unknown5          = reader.ReadUInt16();
    bti->dataOffset        = reader.ReadUInt32();

    size_t imageDataSize = ComputeImageDataSize(
        bti->width, bti->height, bti->imageFormat, bti->imageCount);

    reader.Seek(static_cast<int64_t>(bti->dataOffset), esfa::stream::SeekOffsetType::Start);
    bti->imageData.resize(imageDataSize);
    reader.Read(reinterpret_cast<char*>(bti->imageData.data()), imageDataSize);

    if (bti->paletteNumEntries > 0)
    {
        reader.Seek(static_cast<int64_t>(bti->paletteOffset), esfa::stream::SeekOffsetType::Start);
        bti->paletteData.resize(bti->paletteNumEntries * 2); // palette entries are 2 bytes each
        reader.Read(reinterpret_cast<char*>(bti->paletteData.data()), bti->paletteData.size());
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
    writer.Write(bti->unknown1);
    writer.Write(bti->width);
    writer.Write(bti->height);
    writer.Write(bti->wrapS);
    writer.Write(bti->wrapT);
    writer.Write(bti->paletteFormat);
    writer.Write(bti->paletteNumEntries);
    writer.Write(bti->paletteOffset);
    writer.Write(bti->unknown2);
    writer.Write(bti->magFilter);
    writer.Write(bti->minFilter);
    writer.Write(bti->unknown3);
    writer.Write(bti->imageCount);
    writer.Write(bti->unknown4);
    writer.Write(bti->unknown5);
    writer.Write(bti->dataOffset);

    // todo: any padding bytes between fields that aren't part of a known field are NOT preserved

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
