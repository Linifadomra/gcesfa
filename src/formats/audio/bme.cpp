#include "gcesfa/formats/audio/bme.hpp"

#include <any>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/stream.hpp"

namespace {

uint32_t Bswap32(uint32_t value)
{
    return (value >> 24) | ((value >> 8) & 0x0000FF00u) |
           ((value << 8) & 0x00FF0000u) | (value << 24);
}

uint32_t ReadU32At(const uint8_t* data, size_t size, size_t offset)
{
    if (offset + 4 > size) {
        return 0;
    }
    uint32_t value;
    std::memcpy(&value, data + offset, 4);
    return Bswap32(value);
}

void SwapU32At(uint8_t* data, size_t size, size_t offset)
{
    if (offset + 4 > size) {
        return;
    }
    uint32_t value;
    std::memcpy(&value, data + offset, 4);
    value = Bswap32(value);
    std::memcpy(data + offset, &value, 4);
}

struct RawBmeFile : esfa::interface::ParsedAsset {
    std::vector<uint8_t> data;
};

std::shared_ptr<esfa::interface::ParsedAsset> ParseBme(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto file = std::make_shared<RawBmeFile>();
    file->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(file->data.data()),
                    static_cast<int32_t>(meta.size));
    }

    gcesfa::formats::SwapBmeInPlace(file->data.data(), file->data.size());
    return file;
}

void ExportBme(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto file = std::static_pointer_cast<RawBmeFile>(asset);
    if (!file->data.empty()) {
        writer.Write(reinterpret_cast<char*>(file->data.data()), file->data.size());
    }
}

} // namespace

namespace gcesfa::formats {

void SwapBmeInPlace(uint8_t* data, size_t size)
{
    if (data == nullptr || size < sizeof(BmeHeader)) {
        return;
    }

    const int32_t numEntries = static_cast<int32_t>(ReadU32At(data, size, 0));
    SwapU32At(data, size, 0);

    if (numEntries <= 0) {
        return;
    }

    if (static_cast<size_t>(numEntries) > (size - sizeof(BmeHeader)) / 4) {
        return;
    }

    for (int32_t i = 0; i < numEntries; ++i) {
        SwapU32At(data, size, sizeof(BmeHeader) + static_cast<size_t>(i) * 4);
    }
}

void RegisterBme(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bme", ParseBme);
    registry.RegisterWriter("bme", ExportBme);
}

} // namespace gcesfa::formats
