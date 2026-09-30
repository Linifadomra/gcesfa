#include "gcesfa/formats/audio/bas.hpp"

#include <any>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/stream.hpp"

namespace {

std::shared_ptr<esfa::interface::ParsedAsset> ParseBas(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    if (meta.size < gcesfa::formats::kBasHeaderSize) {
        throw std::runtime_error("ParseBas: file shorter than header");
    }

    reader.Seek(0, esfa::stream::SeekOffsetType::Start);

    auto bas = std::make_shared<gcesfa::formats::BasFile>();
    bas->numSounds = reader.ReadUInt16();
    bas->padding = reader.ReadUInt16();
    bas->control = reader.ReadUInt32();

    const size_t soundBytes = static_cast<size_t>(bas->numSounds) * gcesfa::formats::kBasSoundSize;
    if (gcesfa::formats::kBasHeaderSize + soundBytes > meta.size) {
        throw std::runtime_error(
            "ParseBas: file size " + std::to_string(meta.size) + " is smaller than " +
            std::to_string(bas->numSounds) + " sound records");
    }

    bas->sounds.resize(bas->numSounds);
    for (auto& sound : bas->sounds) {
        sound.soundId = reader.ReadUInt32();
        sound.noteOnTime = reader.ReadSingle();
        sound.noteOffTime = reader.ReadSingle();
        sound.basePitch = reader.ReadSingle();
        sound.flags = reader.ReadUInt32();
        for (auto& value : sound.params) {
            value = reader.ReadUByte();
        }
        sound.reserved = reader.ReadUInt32();
    }

    const size_t tailBytes = meta.size - gcesfa::formats::kBasHeaderSize - soundBytes;
    bas->tail.resize(tailBytes);
    for (auto& value : bas->tail) {
        value = reader.ReadUByte();
    }

    return bas;
}

void ExportBas(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto bas = std::static_pointer_cast<gcesfa::formats::BasFile>(asset);

    if (bas->numSounds != bas->sounds.size()) {
        throw std::runtime_error("ExportBas: header sound count does not match sounds vector");
    }

    writer.Write(bas->numSounds);
    writer.Write(bas->padding);
    writer.Write(bas->control);

    for (const auto& sound : bas->sounds) {
        writer.Write(sound.soundId);
        writer.Write(sound.noteOnTime);
        writer.Write(sound.noteOffTime);
        writer.Write(sound.basePitch);
        writer.Write(sound.flags);
        for (const uint8_t value : sound.params) {
            writer.Write(value);
        }
        writer.Write(sound.reserved);
    }

    for (const uint8_t value : bas->tail) {
        writer.Write(value);
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterBas(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bas", ParseBas);
    registry.RegisterWriter("bas", ExportBas);
}

} // namespace gcesfa::formats
