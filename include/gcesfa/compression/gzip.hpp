#pragma once

/**
 * @file gzip.hpp
 *
 * Decompression utilities for the GNU gzip compressed data format.
 *
 * References:
 *  - https://en.wikipedia.org/wiki/Gzip#File_structure
 */

#include <cstddef>
#include <cstdint>
#include <vector>

namespace gcesfa::compression {

    /**
     * @brief Checks if the provided buffer contains a valid Gzip header (0x1F, 0x8B).
     */
    bool IsGzip(const uint8_t* data, size_t size);

    /**
     * @brief Checks if the provided vector contains a valid Gzip header (0x1F, 0x8B).
     */
    bool IsGzip(const std::vector<uint8_t>& data);

    /**
     * @brief Reads the decompressed size in bytes from the Gzip header.
     */
    uint32_t GzipDecompressedSize(const uint8_t* data, size_t size);

    /**
     * @brief Reads the decompressed size in bytes from the Gzip header.
     */
    uint32_t GzipDecompressedSize(const std::vector<uint8_t>& data);

    /**
     * @brief Decompresses a Gzip compressed byte stream.
     *
     * @param src Pointer to input Gzip compressed data.
     * @param srcSize Size of the input buffer in bytes.
     * @return Decompressed bytes vector.
     * @throws std::runtime_error on invalid header, oversized buffer, or malformed stream.
     */
    std::vector<uint8_t> DecompressGzip(const uint8_t* src, size_t srcSize);

    /**
     * @brief Decompresses a Gzip compressed byte vector.
     */
    std::vector<uint8_t> DecompressGzip(const std::vector<uint8_t>& data);

} // namespace gcesfa::compression

