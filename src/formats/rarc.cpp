#include <cstring>
#include <memory>
#include <stdexcept>

#include "gcesfa/compression/yaz0.hpp"
#include "gcesfa/formats/rarc.hpp"

#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"

namespace {

constexpr uint32_t kRarcMagic = 0x52415243;

constexpr std::size_t kHeaderSize = 0x20;
constexpr std::size_t kInfoSize   = 0x20;
constexpr std::size_t kNodeStride = 0x10;
constexpr std::size_t kFileStride = 0x14;

uint32_t ReadBE32(const uint8_t* p)
{
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
            static_cast<uint32_t>(p[3]);
}

uint16_t ReadBE16(const uint8_t* p)
{
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

void SwapField32(std::vector<uint8_t>& buf, std::size_t offset)
{
    if (offset + sizeof(uint32_t) > buf.size())
    {
        throw std::runtime_error("ParseRarc: 32 bit field out of bounds");
    }

    const uint32_t value = ReadBE32(buf.data() + offset);
    std::memcpy(buf.data() + offset, &value, sizeof(value));
}

void SwapField16(std::vector<uint8_t>& buf, std::size_t offset)
{
    if (offset + sizeof(uint16_t) > buf.size())
    {
        throw std::runtime_error("ParseRarc: 16 bit field out of bounds");
    }

    const uint16_t value = ReadBE16(buf.data() + offset);
    std::memcpy(buf.data() + offset, &value, sizeof(value));
}

void SwapArchive(std::vector<uint8_t>& buf)
{
    if (buf.size() < kHeaderSize)
    {
        throw std::runtime_error("ParseRarc: file smaller than header");
    }

    if (ReadBE32(buf.data()) != kRarcMagic)
    {
        throw std::runtime_error("ParseRarc: bad magic, expected RARC");
    }

    const uint32_t headerLength = ReadBE32(buf.data() + 0x08);

    if (headerLength + kInfoSize > buf.size())
    {
        throw std::runtime_error("ParseRarc: info block out of bounds");
    }

    const uint8_t* info = buf.data() + headerLength;

    const uint32_t nodeCount       = ReadBE32(info + 0x00);
    const uint32_t nodeOffset      = ReadBE32(info + 0x04);
    const uint32_t fileEntryCount  = ReadBE32(info + 0x08);
    const uint32_t fileEntryOffset = ReadBE32(info + 0x0C);

    const std::size_t nodeBase = headerLength + nodeOffset;
    const std::size_t fileBase = headerLength + fileEntryOffset;

    if (nodeBase + static_cast<std::size_t>(nodeCount) * kNodeStride > buf.size())
    {
        throw std::runtime_error("ParseRarc: node table out of bounds");
    }

    if (fileBase + static_cast<std::size_t>(fileEntryCount) * kFileStride > buf.size())
    {
        throw std::runtime_error("ParseRarc: file entry table out of bounds");
    }

    for (std::size_t offset = 0; offset < kHeaderSize; offset += sizeof(uint32_t))
    {
        SwapField32(buf, offset);
    }

    for (std::size_t offset = 0; offset < 0x18; offset += sizeof(uint32_t))
    {
        SwapField32(buf, headerLength + offset);
    }

    SwapField16(buf, headerLength + 0x18);

    for (uint32_t i = 0; i < nodeCount; ++i)
    {
        const std::size_t node = nodeBase + static_cast<std::size_t>(i) * kNodeStride;

        SwapField32(buf, node + 0x00);
        SwapField32(buf, node + 0x04);
        SwapField16(buf, node + 0x08);
        SwapField16(buf, node + 0x0A);
        SwapField32(buf, node + 0x0C);
    }

    for (uint32_t i = 0; i < fileEntryCount; ++i)
    {
        const std::size_t entry = fileBase + static_cast<std::size_t>(i) * kFileStride;

        SwapField16(buf, entry + 0x00);
        SwapField16(buf, entry + 0x02);
        SwapField32(buf, entry + 0x04);
        SwapField32(buf, entry + 0x08);
        SwapField32(buf, entry + 0x0C);
    }
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseRarc(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto archive = std::make_shared<gcesfa::formats::RarcArchive>();

    std::vector<uint8_t> source;
    source.resize(meta.size);

    reader.Seek(0, esfa::stream::SeekOffsetType::Start);

    if (meta.size > 0)
    {
        reader.Read(
            reinterpret_cast<char*>(source.data()),
            static_cast<int32_t>(meta.size));
    }

    if (gcesfa::compression::IsYaz0(source))
    {
        archive->wasYaz0 = true;
        archive->data = gcesfa::compression::Yaz0Decompress(source);
    }
    else
    {
        archive->data = std::move(source);
    }

    SwapArchive(archive->data);

    return archive;
}

void ExportRarc(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto archive = std::static_pointer_cast<gcesfa::formats::RarcArchive>(asset);

    writer.Seek(0, esfa::stream::SeekOffsetType::Start);
    writer.Write(
        reinterpret_cast<char*>(archive->data.data()),
        archive->data.size());
}

} // anonymous namespace

void gcesfa::formats::RegisterRarc(esfa::interface::Registry& registry)
{
    registry.RegisterReader("arc", ParseRarc);
    registry.RegisterWriter("arc", ExportRarc);
}
