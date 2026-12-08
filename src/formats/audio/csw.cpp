/**
 * @file csw.cpp
 *
 * In-place byte swapper and parser for the CSW (Controller Speaker Wave) format.
 */

#include "gcesfa/formats/audio/csw.hpp"
#include "gcesfa/utils/endian_utils.hpp"

#include <algorithm>
#include <any>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/stream.hpp"

namespace {

using gcesfa::utils::ReadU16;
using gcesfa::utils::ReadU32;
using gcesfa::utils::Swap32;

constexpr size_t kHeaderSize      = 0x08;
constexpr size_t kSoundHeaderSize = 0x0C;
constexpr size_t kMaxScoreSamples = 2048;

struct RawSound {
    uint32_t index = 0;
    uint32_t waveSize = 0;
    uint32_t loopStart = 0;
    uint32_t loopEnd = 0;
    size_t dataStart = 0;
    size_t dataSize = 0;
};

inline int16_t ReadS16BE(const uint8_t* p) {
    return static_cast<int16_t>(ReadU16(p, true));
}

inline int16_t ReadS16LE(const uint8_t* p) {
    return static_cast<int16_t>(ReadU16(p, false));
}

double SampleRoughness(const uint8_t* raw, const RawSound& sound, bool littleEndian) {
    const size_t count = std::min(sound.dataSize / 2, kMaxScoreSamples);
    if (count < 8) return std::numeric_limits<double>::max();

    const uint8_t* samples = raw + sound.dataStart;
    int64_t deltaSum = 0;
    int32_t amplitude = 1;
    int32_t previous = littleEndian ? ReadS16LE(samples) : ReadS16BE(samples);

    for (size_t i = 1; i < count; ++i) {
        const int32_t value = littleEndian ? ReadS16LE(samples + i * 2) : ReadS16BE(samples + i * 2);
        deltaSum += std::abs(value - previous);
        amplitude = std::max(amplitude, std::abs(value));
        previous = value;
    }

    return static_cast<double>(deltaSum) / static_cast<double>(count - 1) / static_cast<double>(amplitude);
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseCsw(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto file = std::make_shared<gcesfa::formats::CswFile>();
    file->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(file->data.data()),
                    static_cast<int32_t>(meta.size));
    }

    const uint8_t* raw = file->data.data();
    const size_t size = file->data.size();
    if (size < kHeaderSize) return file;

    bool headerLittle = false;
    uint32_t soundCount = ReadU32(raw + 0x04, true);
    if (soundCount == 0 || soundCount > 0x10000 || size < kHeaderSize + static_cast<size_t>(soundCount) * 4) {
        soundCount = ReadU32(raw + 0x04, false);
        if (soundCount == 0 || soundCount > 0x10000 || size < kHeaderSize + static_cast<size_t>(soundCount) * 4) {
            return file;
        }
        headerLittle = true;
    }

    file->fileSize = ReadU32(raw + 0x00, !headerLittle);

    std::vector<RawSound> rawSounds;
    rawSounds.reserve(soundCount);

    for (uint32_t i = 0; i < soundCount; i++) {
        const uint32_t offset = ReadU32(raw + kHeaderSize + static_cast<size_t>(i) * 4, !headerLittle);
        if (offset == 0 || offset >= size || size - offset < kSoundHeaderSize) continue;

        const uint8_t* soundHeader = raw + offset;
        const uint32_t waveSize  = ReadU32(soundHeader + 0x00, !headerLittle);
        const uint32_t loopStart = ReadU32(soundHeader + 0x04, !headerLittle);
        const uint32_t loopEnd   = ReadU32(soundHeader + 0x08, !headerLittle);
        const size_t dataStart   = offset + kSoundHeaderSize;

        const size_t available = size - dataStart;
        size_t dataSize = waveSize > 0 ? std::min<size_t>(waveSize, available) : available;
        dataSize -= dataSize % 2;
        if (dataSize < 16) continue;

        RawSound sound;
        sound.index = i;
        sound.waveSize  = waveSize;
        sound.loopStart = loopStart;
        sound.loopEnd   = loopEnd;
        sound.dataStart = dataStart;
        sound.dataSize  = dataSize;
        rawSounds.push_back(sound);
    }

    if (rawSounds.empty()) return file;

    double bigScore = 0.0;
    double littleScore = 0.0;
    int scored = 0;
    for (const RawSound& entry : rawSounds) {
        const double big = SampleRoughness(raw, entry, false);
        const double little = SampleRoughness(raw, entry, true);
        if (big == std::numeric_limits<double>::max() || little == std::numeric_limits<double>::max()) continue;
        bigScore += big;
        littleScore += little;
        scored++;
    }
    const bool pcmLittle = (scored > 0 && littleScore < bigScore) || headerLittle;
    file->littleEndian = pcmLittle;

    file->sounds.reserve(rawSounds.size());
    for (const RawSound& entry : rawSounds) {
        gcesfa::formats::CswSoundEntry sound;
        sound.index = entry.index;
        sound.waveSize  = entry.waveSize;
        sound.loopStart = entry.loopStart;
        sound.loopEnd   = entry.loopEnd;

        const size_t count = entry.dataSize / 2;
        sound.samples.resize(count);
        const uint8_t* samples = raw + entry.dataStart;
        for (size_t s = 0; s < count; s++) {
            sound.samples[s] = pcmLittle ? ReadS16LE(samples + s * 2) : ReadS16BE(samples + s * 2);
        }

        file->sounds.push_back(std::move(sound));
    }

    return file;
}

void ExportCsw(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto file = std::static_pointer_cast<gcesfa::formats::CswFile>(asset);
    if (!file->data.empty()) {
        writer.Write(reinterpret_cast<char*>(file->data.data()), file->data.size());
        return;
    }

    const uint32_t count = static_cast<uint32_t>(file->sounds.size());
    if (count == 0) return;

    const uint32_t headerSize = 8u + count * 4u;
    std::vector<uint32_t> offsets;
    offsets.reserve(count);
    uint32_t cursor = headerSize;
    for (const auto& sound : file->sounds) {
        offsets.push_back(cursor);
        cursor += 12u + static_cast<uint32_t>(sound.samples.size() * 2u);
    }

    writer.Write(cursor);
    writer.Write(count);
    for (uint32_t off : offsets) {
        writer.Write(off);
    }
    for (const auto& sound : file->sounds) {
        const uint32_t waveSize = static_cast<uint32_t>(sound.samples.size() * 2u);
        writer.Write(waveSize);
        writer.Write(sound.loopStart);
        writer.Write(sound.loopEnd);
        for (int16_t sample : sound.samples) {
            writer.Write(static_cast<uint16_t>(sample));
        }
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

    const uint32_t soundCount = Swap32(table.soundCount);
    table.fileSize = Swap32(table.fileSize);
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
        soundOffset = Swap32(soundOffset);
        std::memcpy(data + entry, &soundOffset, 4);

        if (soundOffset == 0 || soundOffset + sizeof(CswSoundData) > size) {
            continue;
        }

        CswSoundData sound;
        std::memcpy(&sound, data + soundOffset, sizeof(sound));
        sound.waveSize = Swap32(sound.waveSize);
        sound.loopStart = Swap32(sound.loopStart);
        sound.loopEnd = Swap32(sound.loopEnd);
        std::memcpy(data + soundOffset, &sound, sizeof(sound));
    }
}

} // namespace gcesfa::formats
