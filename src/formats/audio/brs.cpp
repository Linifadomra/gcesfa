#include "gcesfa/formats/audio/brs.hpp"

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

struct RawBrsFile : esfa::interface::ParsedAsset {
    std::vector<uint8_t> data;
};

std::shared_ptr<esfa::interface::ParsedAsset> ParseBrs(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto file = std::make_shared<RawBrsFile>();
    file->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(file->data.data()),
                    static_cast<int32_t>(meta.size));
    }

    gcesfa::formats::SwapBrsInPlace(file->data.data(), file->data.size());
    return file;
}

void ExportBrs(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto file = std::static_pointer_cast<RawBrsFile>(asset);
    if (!file->data.empty()) {
        writer.Write(reinterpret_cast<char*>(file->data.data()), file->data.size());
    }
}

} // namespace

namespace gcesfa::formats {

void SwapBrsInPlace(uint8_t* data, size_t size)
{
    if (data == nullptr || size < 4) {
        return;
    }

    const int32_t sequenceCount = static_cast<int32_t>(ReadU32At(data, size, 0));
    SwapU32At(data, size, 0);

    if (sequenceCount <= 0) {
        return;
    }

    if (static_cast<size_t>(sequenceCount) > (size - 4) / 4) {
        return;
    }

    for (int32_t i = 0; i < sequenceCount; ++i) {
        SwapU32At(data, size, 4 + static_cast<size_t>(i) * 4);
    }

    size_t pos = 4 + static_cast<size_t>(sequenceCount) * 4;
    for (int32_t s = 0; s < sequenceCount; ++s) {
        if (pos + sizeof(BrsSequenceHeader) > size) {
            return;
        }

        const int32_t trackCount = static_cast<int32_t>(ReadU32At(data, size, pos));
        const int32_t noteCount = static_cast<int32_t>(ReadU32At(data, size, pos + 4));
        SwapU32At(data, size, pos);
        SwapU32At(data, size, pos + 4);
        pos += sizeof(BrsSequenceHeader);

        if (trackCount < 0 || noteCount < 0) {
            return;
        }

        // Unused section, one word per note.
        const size_t unknownSize = static_cast<size_t>(noteCount) * 4;
        if (unknownSize > size - pos) {
            return;
        }
        for (int32_t i = 0; i < noteCount; ++i) {
            SwapU32At(data, size, pos + static_cast<size_t>(i) * 4);
        }
        pos += unknownSize;

        // Each one instrument word followed by one key per note.
        for (int32_t t = 0; t < trackCount; ++t) {
            const size_t trackSize = sizeof(BrsInstrument) + static_cast<size_t>(noteCount) * sizeof(BrsKey);
            if (trackSize > size - pos) {
                return;
            }

            SwapU32At(data, size, pos);
            for (int32_t k = 0; k < noteCount * 4; ++k) {
                SwapU32At(data, size, pos + sizeof(BrsInstrument) + static_cast<size_t>(k) * 4);
            }
            pos += trackSize;
        }
    }
}

void RegisterBrs(esfa::interface::Registry& registry)
{
    registry.RegisterReader("brs", ParseBrs);
    registry.RegisterWriter("brs", ExportBrs);
}

} // namespace gcesfa::formats
