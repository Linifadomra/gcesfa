#pragma once

#include <cstdint>
#include <cstring>

namespace gcesfa::utils {

inline uint16_t ReadU16(const uint8_t* p, bool big) {
    return big ? static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) |
                                       static_cast<uint16_t>(p[1]))
               : static_cast<uint16_t>(static_cast<uint16_t>(p[0]) |
                                       (static_cast<uint16_t>(p[1]) << 8));
}

inline uint32_t ReadU32(const uint8_t* p, bool big) {
    return big ? (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
                 (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3])
               : static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
                 (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

inline float ReadF32(const uint8_t* p, bool big) {
    const uint32_t raw = ReadU32(p, big);
    float value = 0.0f;
    std::memcpy(&value, &raw, sizeof(value));
    return value;
}

} // namespace gcesfa::utils
