#pragma once

#include <cstdint>
#include "esfa/processing/binary/writer.hpp"

namespace gcesfa::utils {

inline void WriteFourCC(esfa::binary::Writer& writer, uint32_t tag) {
    char bytes[4] = {
        static_cast<char>((tag >> 24) & 0xFF),
        static_cast<char>((tag >> 16) & 0xFF),
        static_cast<char>((tag >> 8) & 0xFF),
        static_cast<char>(tag & 0xFF)
    };
    writer.Write(bytes, 4);
}

inline void WriteEightCC(esfa::binary::Writer& writer, uint64_t magic) {
    char bytes[8] = {
        static_cast<char>((magic >> 56) & 0xFF),
        static_cast<char>((magic >> 48) & 0xFF),
        static_cast<char>((magic >> 40) & 0xFF),
        static_cast<char>((magic >> 32) & 0xFF),
        static_cast<char>((magic >> 24) & 0xFF),
        static_cast<char>((magic >> 16) & 0xFF),
        static_cast<char>((magic >> 8) & 0xFF),
        static_cast<char>(magic & 0xFF)
    };
    writer.Write(bytes, 8);
}

template <typename T>
inline T Align32(T val) {
    return (val + 31) & ~static_cast<T>(31);
}

#include <array>

inline void WriteBytes(esfa::binary::Writer& writer, const void* data, size_t size) {
    if (size > 0 && data != nullptr) {
        writer.Write(const_cast<char*>(reinterpret_cast<const char*>(data)), size);
    }
}

template <typename T, size_t N>
inline void WriteBytes(esfa::binary::Writer& writer, const std::array<T, N>& arr, size_t size = N * sizeof(T)) {
    if (size > 0) {
        writer.Write(const_cast<char*>(reinterpret_cast<const char*>(arr.data())), size);
    }
}

} // namespace gcesfa::utils
