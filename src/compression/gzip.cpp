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

    int mz_uncompress2_gzip(unsigned char *pDest, mz_ulong *pDest_len, const unsigned char *pSource, mz_ulong *pSource_len)
    {
        mz_stream stream;
        int status;
        memset(&stream, 0, sizeof(stream));

        /* In case mz_ulong is 64-bits (argh I hate longs). */
        if ((mz_uint64)(*pSource_len | *pDest_len) > 0xFFFFFFFFU)
            return MZ_PARAM_ERROR;

        stream.next_in = pSource;
        stream.avail_in = (mz_uint32)*pSource_len;
        stream.next_out = pDest;
        stream.avail_out = (mz_uint32)*pDest_len;

        status = mz_inflateInit2(&stream, -MZ_DEFAULT_WINDOW_BITS);
        if (status != MZ_OK)
            return status;

        status = mz_inflate(&stream, MZ_FINISH);
        *pSource_len = *pSource_len - stream.avail_in;
        if (status != MZ_STREAM_END)
        {
            mz_inflateEnd(&stream);
            return ((status == MZ_BUF_ERROR) && (!stream.avail_in)) ? MZ_DATA_ERROR : status;
        }
        *pDest_len = stream.total_out;

        return mz_inflateEnd(&stream);
    }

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
        printf("GZIP SIZE: %i\n", ret);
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

        uint32_t offset = 10;
        uint8_t flags = src[3];
        bool hasCrc16   = flags & (1 << 1);
        bool hasExtra   = flags & (1 << 2);
        bool hasName    = flags & (1 << 3);
        bool hasComment = flags & (1 << 4);

        if(hasExtra) {
            //uint16_t xlen = 0;
            //memcpy(&xlen, src+offset, sizeof(xlen));
            offset += 2;
        }

        if(hasName) {
            while(src[offset] != '\0') {
                offset++;
            }
            offset++;
        }

        if(hasComment) {
            while(src[offset] != '\0') {
                offset++;
            }
            offset++;
        }

        if(hasCrc16) {
            offset+=2;
        }

        mz_ulong compressedSize = srcSize - offset - 8;
        int ret = mz_uncompress2_gzip(dst.data(), &dstSize, src+offset, &compressedSize);
        printf("MINIZ RETURNED %i\n", ret);

        return dst;
    }

    std::vector<uint8_t> DecompressGzip(const std::vector<uint8_t>& data) {
        return DecompressGzip(data.data(), data.size());
    }

} // namespace gcesfa::compression
