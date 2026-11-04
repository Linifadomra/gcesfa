#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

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

inline float ReadBEFloat(const uint8_t* p) {
    uint32_t val = ReadBE32(p);
    float f = 0.0f;
    std::memcpy(&f, &val, sizeof(float));
    return f;
}

inline uint16_t Swap16(uint16_t val) {
    return static_cast<uint16_t>((val << 8) | (val >> 8));
}

inline uint32_t Swap32(uint32_t val) {
    return ((val >> 24) & 0xFF) |
           ((val >> 8)  & 0xFF00) |
           ((val << 8)  & 0xFF0000) |
           ((val << 24) & 0xFF000000);
}

template <typename T, size_t N>
inline void SwapArray32(T (&arr)[N]) {
    static_assert(sizeof(T) == 1 || sizeof(T) == 4, "SwapArray32 expects 32-bit element types or byte buffers");
    uint32_t* p = reinterpret_cast<uint32_t*>(arr);
    for (size_t i = 0; i < (sizeof(arr) / 4); ++i) {
        p[i] = Swap32(p[i]);
    }
}

inline void SwapSpan32(void* ptr, size_t byteSize) {
    uint32_t* p = reinterpret_cast<uint32_t*>(ptr);
    for (size_t i = 0; i < byteSize / 4; ++i) {
        p[i] = Swap32(p[i]);
    }
}

inline void SwapArray16At(uint8_t* payload, uint32_t payloadSize, uint32_t off, uint32_t count) {
    if (off >= 8 && off - 8 < payloadSize) {
        uint8_t* p = payload + (off - 8);
        for (uint32_t i = 0; i < count; ++i) {
            if ((off - 8) + (i + 1) * 2 > payloadSize) break;
            uint16_t* u = reinterpret_cast<uint16_t*>(p + i * 2);
            *u = Swap16(*u);
        }
    }
}

inline void SwapArray32At(uint8_t* payload, uint32_t payloadSize, uint32_t off, uint32_t count) {
    if (off >= 8 && off - 8 < payloadSize) {
        uint8_t* p = payload + (off - 8);
        for (uint32_t i = 0; i < count; ++i) {
            if ((off - 8) + (i + 1) * 4 > payloadSize) break;
            uint32_t* u = reinterpret_cast<uint32_t*>(p + i * 4);
            *u = Swap32(*u);
        }
    }
}

inline void SwapStridedArray16At(uint8_t* payload, uint32_t payloadSize, uint32_t off, uint32_t entryCount, size_t entryStride, uint32_t elementsPerEntry) {
    if (off >= 8 && off - 8 < payloadSize) {
        uint8_t* p = payload + (off - 8);
        for (uint32_t m = 0; m < entryCount; ++m) {
            if ((off - 8) + m * entryStride + elementsPerEntry * 2 > payloadSize) break;
            uint8_t* entry = p + m * entryStride;
            for (uint32_t i = 0; i < elementsPerEntry; ++i) {
                uint16_t* u = reinterpret_cast<uint16_t*>(entry + i * 2);
                *u = Swap16(*u);
            }
        }
    }
}

namespace detail {
template <typename T>
inline T ReadBEValue(const uint8_t* p);

template <>
inline float ReadBEValue<float>(const uint8_t* p) {
    return ReadBEFloat(p);
}

template <>
inline int16_t ReadBEValue<int16_t>(const uint8_t* p) {
    return static_cast<int16_t>(ReadBE16(p));
}

template <>
inline uint16_t ReadBEValue<uint16_t>(const uint8_t* p) {
    return ReadBE16(p);
}

template <>
inline uint32_t ReadBEValue<uint32_t>(const uint8_t* p) {
    return ReadBE32(p);
}

template <>
inline int32_t ReadBEValue<int32_t>(const uint8_t* p) {
    return static_cast<int32_t>(ReadBE32(p));
}
} // namespace detail

template <typename T>
inline void ReadBEArray(const uint8_t* payload, size_t payloadSize, uint32_t off, uint16_t count, std::vector<T>& out) {
    if (off >= 8 && count > 0) {
        uint32_t vOff = off - 8;
        out.resize(count);
        for (uint16_t k = 0; k < count; ++k) {
            if (vOff + (k + 1) * sizeof(T) > payloadSize) {
                break;
            }
            out[k] = detail::ReadBEValue<T>(payload + vOff + k * sizeof(T));
        }
    }
}

inline void ReadBEFloatArray(const uint8_t* payload, size_t payloadSize, uint32_t off, uint16_t count, std::vector<float>& out) {
    ReadBEArray(payload, payloadSize, off, count, out);
}

inline void ReadBES16Array(const uint8_t* payload, size_t payloadSize, uint32_t off, uint16_t count, std::vector<int16_t>& out) {
    ReadBEArray(payload, payloadSize, off, count, out);
}

inline void ReadBEU16Array(const uint8_t* payload, size_t payloadSize, uint32_t off, uint16_t count, std::vector<uint16_t>& out) {
    ReadBEArray(payload, payloadSize, off, count, out);
}

template <typename T, typename Func>
inline void ReadBEStructArray(const uint8_t* payload, size_t payloadSize, uint32_t off, uint16_t count, size_t entrySize, std::vector<T>& out, Func parseFunc) {
    if (off >= 8 && count > 0) {
        uint32_t base = off - 8;
        out.resize(count);
        for (uint16_t i = 0; i < count; ++i) {
            uint32_t entryOff = base + static_cast<uint32_t>(i * entrySize);
            if (entryOff + entrySize > payloadSize) {
                break;
            }
            parseFunc(payload + entryOff, out[i]);
        }
    }
}

template <size_t N>
inline void ReadBEIndices(const uint8_t* src, std::array<int16_t, N>& dst) {
    for (size_t i = 0; i < N; ++i) {
        dst[i] = static_cast<int16_t>(ReadBE16(src + i * 2));
    }
}

inline uint64_t Swap64(uint64_t v) {
#if defined(_MSC_VER)
    return _byteswap_uint64(v);
#else
    return __builtin_bswap64(v);
#endif
}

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
