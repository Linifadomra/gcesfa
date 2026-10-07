/**
 * @file yaz0.cpp
 *
 * Decompression routines for Nintendo Yaz0 compressed data streams.
 *
 * References:
 *  - http://wiki.tockdom.com/wiki/YAZ0_(File_Format)
 *  - https://github.com/Venomalia/AuroraLib.Compression
 *  - JSystem JKRDecomp / JKRArchive specification
 */

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "gcesfa/compression/yaz0.hpp"
#include "gcesfa/utils/writer_utils.hpp"

namespace gcesfa::compression {

namespace {

using gcesfa::utils::ReadBE32;

constexpr size_t kHeaderSize = 16;
constexpr size_t kMaxDecompressedSize = 128 * 1024 * 1024; // 128 MB safety limit

} // anonymous namespace

bool IsYaz0(const uint8_t* data, size_t size) {
    return data != nullptr && size >= kHeaderSize &&
           data[0] == 'Y' && data[1] == 'a' && data[2] == 'z' && data[3] == '0';
}

bool IsYaz0(const std::vector<uint8_t>& data) {
    return IsYaz0(data.data(), data.size());
}

uint32_t Yaz0DecompressedSize(const uint8_t* data, size_t size) {
    if (!IsYaz0(data, size)) {
        throw std::runtime_error("Yaz0DecompressedSize: Invalid Yaz0 signature");
    }
    return ReadBE32(data + 4);
}

uint32_t Yaz0DecompressedSize(const std::vector<uint8_t>& data) {
    return Yaz0DecompressedSize(data.data(), data.size());
}

std::vector<uint8_t> DecompressYaz0(const uint8_t* src, size_t srcSize) {
    if (!IsYaz0(src, srcSize)) {
        throw std::runtime_error("DecompressYaz0: Invalid Yaz0 signature");
    }

    const uint32_t decompSize = ReadBE32(src + 4);
    if (decompSize > kMaxDecompressedSize) {
        throw std::runtime_error("DecompressYaz0: Decompressed size exceeds limit");
    }

    std::vector<uint8_t> dst(decompSize);
    size_t srcPos = kHeaderSize;
    size_t dstPos = 0;
    uint32_t validBits = 0;
    uint8_t currCodeByte = 0;

    while (dstPos < decompSize && srcPos < srcSize) {
        if (validBits == 0) {
            currCodeByte = src[srcPos++];
            validBits = 8;
        }

        if (currCodeByte & 0x80) {
            if (srcPos >= srcSize) {
                break;
            }
            dst[dstPos++] = src[srcPos++];
        } else {
            if (srcPos + 1 >= srcSize) {
                break;
            }
            const uint8_t b1 = src[srcPos++];
            const uint8_t b2 = src[srcPos++];
            const uint32_t dist = (static_cast<uint32_t>(b1 & 0x0F) << 8) | static_cast<uint32_t>(b2);
            uint32_t numBytes = (b1 >> 4);

            if (numBytes == 0) {
                if (srcPos >= srcSize) {
                    break;
                }
                numBytes = static_cast<uint32_t>(src[srcPos++]) + 0x12;
            } else {
                numBytes += 2;
            }

            if (dist + 1 > dstPos) {
                throw std::runtime_error("DecompressYaz0: Backref distance exceeds current output offset");
            }

            const size_t copySrc = dstPos - (dist + 1);
            for (uint32_t i = 0; i < numBytes && dstPos < decompSize; ++i) {
                dst[dstPos++] = dst[copySrc + i];
            }
        }

        currCodeByte <<= 1;
        --validBits;
    }

    if (dstPos < decompSize) {
        throw std::runtime_error(
            "DecompressYaz0: truncated stream (" + std::to_string(dstPos) + "/" +
            std::to_string(decompSize) + " bytes decoded)");
    }

    return dst;
}

std::vector<uint8_t> DecompressYaz0(const std::vector<uint8_t>& data) {
    return DecompressYaz0(data.data(), data.size());
}

} // namespace gcesfa::compression
