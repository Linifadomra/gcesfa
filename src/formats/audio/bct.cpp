#include "gcesfa/formats/audio/bct.hpp"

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

uint16_t Bswap16(uint16_t value)
{
    return static_cast<uint16_t>((value >> 8) | (value << 8));
}

uint32_t Bswap32(uint32_t value)
{
    return (value >> 24) | ((value >> 8) & 0x0000FF00u) |
           ((value << 8) & 0x00FF0000u) | (value << 24);
}

struct RawBctFile : esfa::interface::ParsedAsset {
    std::vector<uint8_t> data;
};

std::shared_ptr<esfa::interface::ParsedAsset> ParseBct(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto file = std::make_shared<RawBctFile>();
    file->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(file->data.data()),
                    static_cast<int32_t>(meta.size));
    }

    gcesfa::formats::SwapBctInPlace(file->data.data(), file->data.size());
    return file;
}

void ExportBct(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto file = std::static_pointer_cast<RawBctFile>(asset);
    if (!file->data.empty()) {
        writer.Write(reinterpret_cast<char*>(file->data.data()), file->data.size());
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterBct(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bct", ParseBct);
    registry.RegisterWriter("bct", ExportBct);
}

void SwapBctInPlace(uint8_t* data, size_t size)
{
    if (data == nullptr || size < sizeof(BctHeader)) {
        return;
    }

    BctHeader header;
    std::memcpy(&header, data, sizeof(header));

    const uint32_t soundCount = Bswap32(header.soundCount);
    const uint32_t parameterTableOffset = Bswap32(header.parameterTableOffset);
    const uint32_t nameTableOffset = Bswap32(header.nameTableOffset);
    header.soundCount = soundCount;
    header.parameterTableOffset = parameterTableOffset;
    header.nameTableOffset = nameTableOffset;
    std::memcpy(data, &header, sizeof(header));

    // Parameter table
    for (uint32_t i = 0; i < soundCount; ++i) {
        const size_t entry = parameterTableOffset + static_cast<size_t>(i) * sizeof(BctParameter);
        if (entry + sizeof(BctParameter) > size) {
            break;
        }

        BctParameter parameter;
        std::memcpy(&parameter, data + entry, sizeof(parameter));
        parameter.soundIndex = Bswap16(parameter.soundIndex);
        parameter.unknown04 = Bswap16(parameter.unknown04);
        std::memcpy(data + entry, &parameter, sizeof(parameter));
    }

    // Name table, one u32 name offset per sound.
    for (uint32_t i = 0; i < soundCount; ++i) {
        const size_t entry = nameTableOffset + static_cast<size_t>(i) * 4;
        if (entry + 4 > size) {
            break;
        }

        uint32_t nameOffset;
        std::memcpy(&nameOffset, data + entry, 4);
        nameOffset = Bswap32(nameOffset);
        std::memcpy(data + entry, &nameOffset, 4);
    }
}

} // namespace gcesfa::formats
