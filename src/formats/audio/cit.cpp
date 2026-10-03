#include "gcesfa/formats/audio/cit.hpp"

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

int16_t BswapI16(int16_t value)
{
    return static_cast<int16_t>(Bswap16(static_cast<uint16_t>(value)));
}

int32_t BswapI32(int32_t value)
{
    return static_cast<int32_t>(Bswap32(static_cast<uint32_t>(value)));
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

struct RawCitFile : esfa::interface::ParsedAsset {
    std::vector<uint8_t> data;
};

std::shared_ptr<esfa::interface::ParsedAsset> ParseCit(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto file = std::make_shared<RawCitFile>();
    file->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(file->data.data()),
                    static_cast<int32_t>(meta.size));
    }

    gcesfa::formats::SwapCitInPlace(file->data.data(), file->data.size());
    return file;
}

void ExportCit(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto file = std::static_pointer_cast<RawCitFile>(asset);
    if (!file->data.empty()) {
        writer.Write(reinterpret_cast<char*>(file->data.data()), file->data.size());
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterCit(esfa::interface::Registry& registry)
{
    registry.RegisterReader("cit", ParseCit);
    registry.RegisterWriter("cit", ExportCit);
}

void SwapCitInPlace(uint8_t* data, size_t size)
{
    if (data == nullptr || size < sizeof(CitHeader)) {
        return;
    }

    CitHeader header;
    std::memcpy(&header, data, sizeof(header));

    const int16_t chordCount = BswapI16(header.chordCount);
    const int16_t scaleCount = BswapI16(header.scaleCount);
    header.padding = BswapI32(header.padding);
    header.fileLength = BswapI32(header.fileLength);
    header.chordCount = chordCount;
    header.scaleCount = scaleCount;
    std::memcpy(data, &header, sizeof(header));

    // Chord offsets.
    for (int32_t i = 0; i < chordCount; ++i) {
        SwapU32At(data, size, sizeof(CitHeader) + static_cast<size_t>(i) * 4);
    }

    // Scale pair offsets, then the two pointers of each pair.
    for (int32_t i = 0; i < scaleCount; ++i) {
        const size_t entry = sizeof(CitHeader) + static_cast<size_t>(chordCount + i) * 4;
        const uint32_t pairOffset = ReadU32At(data, size, entry);
        SwapU32At(data, size, entry);

        if (pairOffset + sizeof(CitScalePair) > size) {
            continue;
        }

        CitScalePair pair;
        std::memcpy(&pair, data + pairOffset, sizeof(pair));
        pair.scaleA = BswapI32(pair.scaleA);
        pair.scaleB = BswapI32(pair.scaleB);
        std::memcpy(data + pairOffset, &pair, sizeof(pair));
    }
}

} // namespace gcesfa::formats
