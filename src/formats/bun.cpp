#include "gcesfa/formats/bun.hpp"

#include <any>
#include <cstddef>
#include <cstring>
#include <memory>
#include <utility>

#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/interface/registry.hpp"

namespace {

static uint16_t Swap16(uint16_t val) {
    return static_cast<uint16_t>((val >> 8) | (val << 8));
}

static uint32_t Swap32(uint32_t val) {
    return ((val >> 24) | ((val & 0x00FF0000) >> 8) | ((val & 0x0000FF00) << 8) | (val << 24));
}

static void SwapBtiHeaderData(uint8_t* data, std::size_t size) {
    if (!data || size < 32) return;

    auto swapU16At = [&](std::size_t off) {
        uint16_t v;
        std::memcpy(&v, data + off, 2);
        v = Swap16(v);
        std::memcpy(data + off, &v, 2);
    };
    auto swapU32At = [&](std::size_t off) {
        uint32_t v;
        std::memcpy(&v, data + off, 4);
        v = Swap32(v);
        std::memcpy(data + off, &v, 4);
    };

    swapU16At(2);  // width
    swapU16At(4);  // height
    swapU16At(10); // paletteNumEntries
    swapU32At(12); // paletteOffset
    swapU16At(26); // lodBias
    swapU32At(28); // dataOffset
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseBun(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& /*meta*/,
    std::any& /*ctx*/)
{
    auto archive = std::make_shared<gcesfa::formats::BunArchive>();
    const bool swapEmbeddedBti =
        reader.GetEndianness() == esfa::bit::Endianness::Big &&
        esfa::bit::Endianness::Big != esfa::bit::Endianness::Native;
    uint32_t fileCount = reader.ReadUInt32();

    for (uint32_t i = 0; i < fileCount; i++) {
        gcesfa::formats::BunItem item;
        item.type = reader.ReadUInt32();
        item.size = reader.ReadUInt32();
        uint32_t nameLen = reader.ReadUInt32();

        item.name.resize(nameLen);
        if (nameLen > 0) {
            reader.Read(item.name.data(), static_cast<int32_t>(nameLen));
        }

        item.data.resize(item.size);
        if (item.size > 0) {
            reader.Read(reinterpret_cast<char*>(item.data.data()), static_cast<int32_t>(item.size));
        }

        if (swapEmbeddedBti && item.type == 1 && item.data.size() >= 32) {
            SwapBtiHeaderData(item.data.data(), item.data.size());
        }

        archive->items.push_back(std::move(item));
    }

    return archive;
}

void ExportBun(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto archive = std::static_pointer_cast<gcesfa::formats::BunArchive>(asset);

    writer.Write(static_cast<uint32_t>(archive->items.size()));

    for (const auto& item : archive->items) {
        writer.Write(item.type);
        writer.Write(item.size);
        writer.Write(static_cast<uint32_t>(item.name.size()));
        if (!item.name.empty()) {
            writer.Write(const_cast<char*>(item.name.data()), item.name.size());
        }
        if (!item.data.empty()) {
            writer.Write(const_cast<char*>(reinterpret_cast<const char*>(item.data.data())), item.data.size());
        }
    }
}

} // anonymous namespace

void gcesfa::formats::RegisterBun(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bun", ParseBun);
    registry.RegisterWriter("bun", ExportBun);
}
