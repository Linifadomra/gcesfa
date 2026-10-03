#include "gcesfa/formats/audio/bmt.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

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

} // namespace

namespace gcesfa::formats {

void SwapBmtInPlace(uint8_t* data, size_t size)
{
    if (data == nullptr || size < sizeof(BmtHeader)) {
        return;
    }

    BmtHeader header;
    std::memcpy(&header, data, sizeof(header));

    const int32_t melodyCount = static_cast<int32_t>(Bswap32(static_cast<uint32_t>(header.melodyCount)));
    const uint32_t infoOffset = Bswap32(static_cast<uint32_t>(header.melodyInfoOffset));
    const uint32_t namesOffset = Bswap32(static_cast<uint32_t>(header.melodyNamesOffset));

    SwapU32At(data, size, 0x00);
    SwapU32At(data, size, 0x04);
    SwapU32At(data, size, 0x08);
    SwapU32At(data, size, 0x0C);

    if (melodyCount <= 0) {
        return;
    }

    // Melody information, one entry per melody.
    for (int32_t i = 0; i < melodyCount; ++i) {
        const size_t entry = static_cast<size_t>(infoOffset) + static_cast<size_t>(i) * sizeof(BmtMelodyInfo);
        SwapU16At(data, size, entry + 4);
    }

    // Melody name offsets.
    for (int32_t i = 0; i < melodyCount; ++i) {
        SwapU32At(data, size, static_cast<size_t>(namesOffset) + static_cast<size_t>(i) * 4);
    }
}

} // namespace gcesfa::formats
