/**
 * @file gzip.cpp
 *
 * Decompression utilities for the GNU gzip compressed data format.
 *
 * References:
 *  - https://en.wikipedia.org/wiki/Gzip#File_structure
 */

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

#include "gcesfa/compression/gzip.hpp"
#include "miniz.h"

namespace gcesfa::compression {

    bool IsGzip(const uint8_t* data, size_t size) {
        return data != nullptr && size >= 2 &&
        data[0] == 0x1F && data[1] == 0x8B;
    }

    bool IsGzip(const std::vector<uint8_t>& data) {
        return IsGzip(data.data(), data.size());
    }

    uint32_t GzipDecompressedSize(const uint8_t* data, size_t size) {
        if (!IsGzip(data, size)) {
            throw std::runtime_error("GzipDecompressedSize: Invalid Gzip signature");
        }
        uint32_t ret = 0;
        memcpy(&ret, data + size - 4, sizeof(uint32_t));
        return ret;
    }

    uint32_t GzipDecompressedSize(const std::vector<uint8_t>& data) {
        return GzipDecompressedSize(data.data(), data.size());
    }

    std::vector<uint8_t> DecompressGzip(const uint8_t* src, size_t srcSize) {
        if (!IsGzip(src, srcSize)) {
            throw std::runtime_error("DecompressGzip: Invalid Gzip signature");
        }

        mz_ulong dstSize = GzipDecompressedSize(src, srcSize);
        std::vector<uint8_t> dst(dstSize);

        int offset = 10;
        uint8_t flags = src[3];
        bool hasCrc16 = flags & (1 << 1);
        bool hasExtra = flags & (1 << 2);
        bool hasName = flags & (1 << 3);
        bool hasComment = flags & (1 << 4);

        if(hasExtra) {
            uint16_t xlen = 0;
            memcpy(&xlen, src+offset, sizeof(xlen));
            offset += 2 + xlen;
        }

        if(hasName) {
            while(src[offset] != '\0') {
                offset++;
            }
        }

        if(hasComment) {
            while(src[offset] != '\0') {
                offset++;
            }
        }

        if(hasCrc16) {
            offset+=2;
        }

        mz_uncompress2(dst.data(), &dstSize, src, &srcSize);


        return dst;
    }

    std::vector<uint8_t> DecompressGzip(const std::vector<uint8_t>& data) {
        return DecompressGzip(data.data(), data.size());
    }

} // namespace gcesfa::compression
