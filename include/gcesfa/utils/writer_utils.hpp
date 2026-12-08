#pragma once

#include <cstddef>
#include <cstdint>
#include "esfa/processing/binary/writer.hpp"

namespace gcesfa::utils {

constexpr uint32_t MakeFourCC(char a, char b, char c, char d) {
    return (static_cast<uint32_t>(static_cast<uint8_t>(a)) << 24) |
           (static_cast<uint32_t>(static_cast<uint8_t>(b)) << 16) |
           (static_cast<uint32_t>(static_cast<uint8_t>(c)) << 8)  |
            static_cast<uint32_t>(static_cast<uint8_t>(d));
}

inline uint32_t ReadBE32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8)  |
            static_cast<uint32_t>(p[3]);
}

inline uint16_t ReadBE16(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

// NOTE: this is "technically" not correct.
// The output is not a canonical GameCube asset because we
// intentionally flip the byte order of CC fields.
//
// As far as we know, all CCs read at runtime are consumed as
// integer values (u32/u64), rather than via memcmp/strcmp.
// This lets the PC runtime use the original GameCube code
// without having to patch TONS of switch statements, etc.
//
// If that assumption is ever found to be incorrect, code that
// expects CCs as literal byte/char sequences will break. In that
// case, either update those callsites to compare integer values,
// or stop swapping the CC bytes here and handle the endianness
// at the affected callsites instead. Either way, this will require
// updating the affected comparisons.
// TODO: fix for big endian :p

inline void WriteFourCC(esfa::binary::Writer& writer, uint32_t tag) {
    char bytes[4];
    if (writer.GetEndianness() == esfa::bit::Endianness::Big) {
        bytes[0] = static_cast<char>((tag >> 24) & 0xFF);
        bytes[1] = static_cast<char>((tag >> 16) & 0xFF);
        bytes[2] = static_cast<char>((tag >> 8) & 0xFF);
        bytes[3] = static_cast<char>(tag & 0xFF);
    } else {
        bytes[0] = static_cast<char>(tag & 0xFF);
        bytes[1] = static_cast<char>((tag >> 8) & 0xFF);
        bytes[2] = static_cast<char>((tag >> 16) & 0xFF);
        bytes[3] = static_cast<char>((tag >> 24) & 0xFF);
    }
    writer.Write(bytes, 4);
}

inline void WriteEightCC(esfa::binary::Writer& writer, uint64_t magic) {
    char bytes[8];
    if (writer.GetEndianness() == esfa::bit::Endianness::Big) {
        bytes[0] = static_cast<char>((magic >> 56) & 0xFF);
        bytes[1] = static_cast<char>((magic >> 48) & 0xFF);
        bytes[2] = static_cast<char>((magic >> 40) & 0xFF);
        bytes[3] = static_cast<char>((magic >> 32) & 0xFF);
        bytes[4] = static_cast<char>((magic >> 24) & 0xFF);
        bytes[5] = static_cast<char>((magic >> 16) & 0xFF);
        bytes[6] = static_cast<char>((magic >> 8) & 0xFF);
        bytes[7] = static_cast<char>(magic & 0xFF);
    } else {
        bytes[0] = static_cast<char>(magic & 0xFF);
        bytes[1] = static_cast<char>((magic >> 8) & 0xFF);
        bytes[2] = static_cast<char>((magic >> 16) & 0xFF);
        bytes[3] = static_cast<char>((magic >> 24) & 0xFF);
        bytes[4] = static_cast<char>((magic >> 32) & 0xFF);
        bytes[5] = static_cast<char>((magic >> 40) & 0xFF);
        bytes[6] = static_cast<char>((magic >> 48) & 0xFF);
        bytes[7] = static_cast<char>((magic >> 56) & 0xFF);
    }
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

inline void WriteZeros(esfa::binary::Writer& writer, size_t count) {
    static constexpr char kZeroChunk[64] = {};
    while (count > 0) {
        const size_t step = count < sizeof(kZeroChunk) ? count : sizeof(kZeroChunk);
        writer.Write(const_cast<char*>(kZeroChunk), step);
        count -= step;
    }
}

template <typename T, size_t N>
inline void WriteBytes(esfa::binary::Writer& writer, const std::array<T, N>& arr, size_t size = N * sizeof(T)) {
    if (size > 0) {
        writer.Write(const_cast<char*>(reinterpret_cast<const char*>(arr.data())), size);
    }
}

} // namespace gcesfa::utils
