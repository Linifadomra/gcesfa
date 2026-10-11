#include "gcesfa/formats/audio/bas.hpp"

#include <any>
#include <cstddef>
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
        sound.startFrame = reader.ReadSingle();
        sound.endFrame = reader.ReadSingle();
        sound.pitch = reader.ReadSingle();
        sound.flags = reader.ReadUInt32();
        sound.volume = reader.ReadUByte();
        sound.pitchFactor = reader.ReadUByte();
        sound.loopCount = reader.ReadUByte();
        sound.panning = reader.ReadUByte();
        sound.volumeFactor = reader.ReadUByte();
        sound.repeatInterval = reader.ReadUByte();
        sound.unknown1A = reader.ReadUByte();
        sound.padding = reader.ReadUByte();
        sound.unknown1C = reader.ReadUInt32();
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
        writer.Write(sound.startFrame);
        writer.Write(sound.endFrame);
        writer.Write(sound.pitch);
        writer.Write(sound.flags);
        writer.Write(sound.volume);
        writer.Write(sound.pitchFactor);
        writer.Write(sound.loopCount);
        writer.Write(sound.panning);
        writer.Write(sound.volumeFactor);
        writer.Write(sound.repeatInterval);
        writer.Write(sound.unknown1A);
        writer.Write(sound.padding);
        writer.Write(sound.unknown1C);
    }

    for (const uint8_t value : bas->tail) {
        writer.Write(value);
    }
}

void RequireRange(size_t size, size_t offset, size_t length, const char* context)
{
    if (size < length || offset > size - length) {
        throw std::runtime_error(std::string(context) + ": field at offset " +
                                 std::to_string(offset) + " runs past the end of the " +
                                 std::to_string(size) + " byte buffer");
    }
}

void Reverse16(uint8_t* data, size_t size, size_t offset, const char* context)
{
    RequireRange(size, offset, sizeof(uint16_t), context);
    uint8_t* field = data + offset;
    const uint8_t byte0 = field[0];
    field[0] = field[1];
    field[1] = byte0;
}

void Reverse32(uint8_t* data, size_t size, size_t offset, const char* context)
{
    RequireRange(size, offset, sizeof(uint32_t), context);
    uint8_t* field = data + offset;
    const uint8_t byte0 = field[0];
    const uint8_t byte1 = field[1];
    field[0] = field[3];
    field[1] = field[2];
    field[2] = byte1;
    field[3] = byte0;
}

uint16_t Load16BE(const uint8_t* field)
{
    return static_cast<uint16_t>((static_cast<uint32_t>(field[0]) << 8) |
                                 static_cast<uint32_t>(field[1]));
}

} // namespace

namespace gcesfa::formats {

void RegisterBas(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bas", ParseBas);
    registry.RegisterWriter("bas", ExportBas);
}

void SwapBasInPlace(uint8_t* data, size_t size)
{
    const char* const context = "SwapBasInPlace";

    if (data == nullptr) {
        throw std::runtime_error(std::string(context) + ": null buffer");
    }
    if (size < kBasHeaderSize) {
        throw std::runtime_error(std::string(context) + ": buffer smaller than BAS header");
    }

    const uint16_t numSounds = Load16BE(data);
    const size_t soundBytes = static_cast<size_t>(numSounds) * kBasSoundSize;
    if (kBasHeaderSize + soundBytes > size) {
        throw std::runtime_error(
            std::string(context) + ": file size " + std::to_string(size) +
            " is smaller than " + std::to_string(numSounds) + " sound records");
    }

    Reverse16(data, size, 0, context);  // numSounds
    Reverse16(data, size, 2, context);  // padding
    Reverse32(data, size, 4, context);  // control

    for (uint16_t i = 0; i < numSounds; ++i) {
        const size_t base = kBasHeaderSize + static_cast<size_t>(i) * kBasSoundSize;
        Reverse32(data, size, base + 0x00, context);  // soundId
        Reverse32(data, size, base + 0x04, context);  // startFrame
        Reverse32(data, size, base + 0x08, context);  // endFrame
        Reverse32(data, size, base + 0x0C, context);  // pitch
        Reverse32(data, size, base + 0x10, context);  // flags
        // 0x14..0x1B: byte fields, endian-neutral
        Reverse32(data, size, base + 0x1C, context);  // unknown1C
    }
}

} // namespace gcesfa::formats
