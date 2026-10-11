#include "gcesfa/formats/audio/csw.hpp"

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

struct RawCswFile : esfa::interface::ParsedAsset {
    std::vector<uint8_t> data;
};

std::shared_ptr<esfa::interface::ParsedAsset> ParseCsw(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto file = std::make_shared<RawCswFile>();
    file->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(file->data.data()),
                    static_cast<int32_t>(meta.size));
    }

    gcesfa::formats::SwapCswInPlace(file->data.data(), file->data.size());
    return file;
}

void ExportCsw(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto file = std::static_pointer_cast<RawCswFile>(asset);
    if (!file->data.empty()) {
        writer.Write(reinterpret_cast<char*>(file->data.data()), file->data.size());
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterCsw(esfa::interface::Registry& registry)
{
    registry.RegisterReader("csw", ParseCsw);
    registry.RegisterWriter("csw", ExportCsw);
}

void SwapCswInPlace(uint8_t* data, size_t size)
{
    if (data == nullptr || size < sizeof(CswSoundOffsetTable)) {
        return;
    }

    CswSoundOffsetTable table;
    std::memcpy(&table, data, sizeof(table));

    const uint32_t soundCount = Bswap32(table.soundCount);
    table.fileSize = Bswap32(table.fileSize);
    table.soundCount = soundCount;
    std::memcpy(data, &table, sizeof(table));

    // One sound offset per sound after the table.
    for (uint32_t i = 0; i < soundCount; ++i) {
        const size_t entry = sizeof(CswSoundOffsetTable) + static_cast<size_t>(i) * 4;
        if (entry + 4 > size) {
            break;
        }

        uint32_t soundOffset;
        std::memcpy(&soundOffset, data + entry, 4);
        soundOffset = Bswap32(soundOffset);
        std::memcpy(data + entry, &soundOffset, 4);

        if (soundOffset == 0 || soundOffset + sizeof(CswSoundData) > size) {
            continue;
        }

        CswSoundData sound;
        std::memcpy(&sound, data + soundOffset, sizeof(sound));
        sound.waveSize = Bswap32(sound.waveSize);
        sound.loopStart = Bswap32(sound.loopStart);
        sound.loopEnd = Bswap32(sound.loopEnd);
        std::memcpy(data + soundOffset, &sound, sizeof(sound));
    }
}

} // namespace gcesfa::formats
