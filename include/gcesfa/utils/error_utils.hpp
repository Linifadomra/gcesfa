#pragma once

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>

namespace gcesfa::utils {

inline std::string FormatFourCC(uint32_t fourcc) {
    char chars[5];
    chars[0] = static_cast<char>((fourcc >> 24) & 0xFF);
    chars[1] = static_cast<char>((fourcc >> 16) & 0xFF);
    chars[2] = static_cast<char>((fourcc >> 8) & 0xFF);
    chars[3] = static_cast<char>(fourcc & 0xFF);
    chars[4] = '\0';

    bool printable = true;
    for (int i = 0; i < 4; ++i) {
        if (!std::isprint(static_cast<unsigned char>(chars[i]))) {
            printable = false;
            break;
        }
    }

    char buf[64];
    if (printable) {
        std::snprintf(buf, sizeof(buf), "'%s' (0x%08X)", chars, fourcc);
    } else {
        std::snprintf(buf, sizeof(buf), "0x%08X", fourcc);
    }
    return std::string(buf);
}

inline std::string FormatFourCCFromBytes(const uint8_t* data, size_t size) {
    if (!data || size == 0) {
        return "<empty>";
    }
    if (size < 4) {
        char buf[32];
        if (size == 1) std::snprintf(buf, sizeof(buf), "0x%02X", data[0]);
        else if (size == 2) std::snprintf(buf, sizeof(buf), "0x%02X%02X", data[0], data[1]);
        else std::snprintf(buf, sizeof(buf), "0x%02X%02X%02X", data[0], data[1], data[2]);
        return std::string(buf);
    }
    uint32_t val = (static_cast<uint32_t>(data[0]) << 24) |
                   (static_cast<uint32_t>(data[1]) << 16) |
                   (static_cast<uint32_t>(data[2]) << 8)  |
                    static_cast<uint32_t>(data[3]);
    return FormatFourCC(val);
}

[[nodiscard]] inline std::string EscapeName(std::string_view name) {
    constexpr std::string_view kDigits = "0123456789ABCDEF";
    std::string escaped;
    for (const unsigned char c : name) {
        if (c < 0x80) {
            escaped += static_cast<char>(c);
        } else {
            escaped += {'%', kDigits[c >> 4], kDigits[c & 0xF]};
        }
    }
    return escaped;
}

} // namespace gcesfa::utils
