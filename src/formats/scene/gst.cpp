#include "gcesfa/formats/scene/gst.hpp"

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

uint16_t ReadU16At(const uint8_t* data, size_t size, size_t offset)
{
    if (offset + 2 > size) {
        return 0;
    }
    uint16_t value;
    std::memcpy(&value, data + offset, 2);
    return value;
}

void SwapU16At(uint8_t* data, size_t size, size_t offset)
{
    if (offset + 2 > size) {
        return;
    }
    uint16_t value;
    std::memcpy(&value, data + offset, 2);
    value = Bswap16(value);
    std::memcpy(data + offset, &value, 2);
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

struct RawGstFile : esfa::interface::ParsedAsset {
    std::vector<uint8_t> data;
};

std::shared_ptr<esfa::interface::ParsedAsset> ParseGst(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto file = std::make_shared<RawGstFile>();
    file->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(file->data.data()),
                    static_cast<int32_t>(meta.size));
    }

    gcesfa::formats::SwapGstInPlace(file->data.data(), file->data.size());
    return file;
}

void ExportGst(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto file = std::static_pointer_cast<RawGstFile>(asset);
    if (!file->data.empty()) {
        writer.Write(reinterpret_cast<char*>(file->data.data()), file->data.size());
    }
}

} // namespace

namespace gcesfa::formats {

void SwapGstInPlace(uint8_t* data, size_t size)
{
    if (data == nullptr || size < sizeof(GstPacketHeader)) {
        return;
    }

    size_t pos = 0;
    while (pos + sizeof(GstPacketHeader) <= size) {
        const uint8_t packetSize = data[pos + 1];
        if (packetSize < sizeof(GstPacketHeader) || pos + packetSize > size) {
            return;
        }

        const size_t packetEnd = pos + packetSize;

        const uint16_t flags = Bswap16(ReadU16At(data, size, pos + 2));
        SwapU16At(data, size, pos + 2);

        size_t cursor = pos + sizeof(GstPacketHeader);
        auto room = [&](size_t count) { return cursor + count <= packetEnd; };

        if (flags & GstUpdatePosition) {
            if (!room(6)) {
                return;
            }
            SwapU16At(data, size, cursor + 0);
            SwapU16At(data, size, cursor + 2);
            SwapU16At(data, size, cursor + 4);
            cursor += 6;
        }
        if (flags & GstUpdateVelocity) {
            if (!room(3)) {
                return;
            }
            cursor += 3;
        }
        if (flags & GstUpdateScale) {
            if (!room(3)) {
                return;
            }
            cursor += 3;
        }
        if (flags & GstUpdateRotationX) {
            if (!room(1)) {
                return;
            }
            cursor += 1;
        }
        if (flags & GstUpdateRotationY) {
            if (!room(1)) {
                return;
            }
            cursor += 1;
        }
        if (flags & GstUpdateRotationZ) {
            if (!room(1)) {
                return;
            }
            cursor += 1;
        }
        if (flags & GstUpdateAnimName) {
            while (cursor < packetEnd && data[cursor] != 0) {
                cursor++;
            }
            if (cursor >= packetEnd) {
                return;
            }
            cursor++;
        }
        if (flags & GstUpdateAnimHash) {
            if (!room(4)) {
                return;
            }
            SwapU32At(data, size, cursor);
            cursor += 4;
        }
        if (flags & GstUpdateAnimFrame) {
            if (!room(2)) {
                return;
            }
            SwapU16At(data, size, cursor);
            cursor += 2;
        }
        for (uint16_t bit = GstUpdateTrackWeight0; bit <= GstUpdateTrackWeight3; bit <<= 1) {
            if ((flags & bit) != 0) {
                if (!room(1)) {
                    return;
                }
                cursor += 1;
            }
        }
        if (flags & GstUpdateAnimRate) {
            if (!room(1)) {
                return;
            }
            cursor += 1;
        }

        pos = packetEnd;
    }
}

void RegisterGst(esfa::interface::Registry& registry)
{
    registry.RegisterReader("gst", ParseGst);
    registry.RegisterWriter("gst", ExportGst);
}

} // namespace gcesfa::formats
