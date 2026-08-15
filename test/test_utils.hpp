#pragma once

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace gcesfa::test {

inline void PushU8(std::vector<uint8_t>& buf, uint8_t val) {
    buf.push_back(val);
}

inline void PushBytes(std::vector<uint8_t>& buf, const uint8_t* data, size_t size) {
    buf.insert(buf.end(), data, data + size);
}

inline void WriteBytes(std::vector<uint8_t>& buf, const uint8_t* data, size_t size) {
    buf.insert(buf.end(), data, data + size);
}


inline void PushU16BE(std::vector<uint8_t>& buf, uint16_t val) {
    buf.push_back(static_cast<uint8_t>((val >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>(val & 0xFF));
}

inline void PushU32BE(std::vector<uint8_t>& buf, uint32_t val) {
    buf.push_back(static_cast<uint8_t>((val >> 24) & 0xFF));
    buf.push_back(static_cast<uint8_t>((val >> 16) & 0xFF));
    buf.push_back(static_cast<uint8_t>((val >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>(val & 0xFF));
}

inline void PushU64BE(std::vector<uint8_t>& buf, uint64_t val) {
    for (int i = 7; i >= 0; --i) {
        buf.push_back(static_cast<uint8_t>((val >> (i * 8)) & 0xFF));
    }
}


inline void PushFloatBE(std::vector<uint8_t>& buf, float val) {
    uint32_t raw = 0;
    std::memcpy(&raw, &val, sizeof(float));
    PushU32BE(buf, raw);
}

inline void PushTagBE(std::vector<uint8_t>& buf, const char tag[4]) {
    buf.push_back(static_cast<uint8_t>(tag[0]));
    buf.push_back(static_cast<uint8_t>(tag[1]));
    buf.push_back(static_cast<uint8_t>(tag[2]));
    buf.push_back(static_cast<uint8_t>(tag[3]));
}

inline void PushFourCC(std::vector<uint8_t>& buf, const char* fourcc) {
    for (int i = 0; i < 4; ++i) {
        buf.push_back(static_cast<uint8_t>(fourcc[i]));
    }
}

inline void PadTo32(std::vector<uint8_t>& buf, uint32_t start = 0) {
    while ((buf.size() - start) % 32 != 0) {
        buf.push_back(0);
    }
}


inline void WriteTestFile(const std::filesystem::path& path, const std::vector<uint8_t>& bytes) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        throw std::runtime_error("failed to create '" + path.string() + "'");
    }
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

inline std::vector<uint8_t> ReadFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        throw std::runtime_error("failed to open '" + path.string() + "'");
    }
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

} // namespace gcesfa::test
