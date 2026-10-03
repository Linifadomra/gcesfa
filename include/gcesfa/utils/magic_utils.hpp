#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace gcesfa::utils {

/**
 * Returns true when data begins with the given magic bytes.
 */
inline bool HasMagic(const uint8_t* data, size_t size, const char* magic, size_t magicSize) {
    if (data == nullptr || magic == nullptr || size < magicSize) {
        return false;
    }
    return std::memcmp(data, magic, magicSize) == 0;
}

} // namespace gcesfa::utils
