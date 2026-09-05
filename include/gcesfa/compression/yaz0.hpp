#pragma once

/**
 * @file yaz0.hpp
 *
 * Decompression utilities for the Nintendo Yaz0 compressed data format.
 *
 * References:
 *  - http://wiki.tockdom.com/wiki/YAZ0_(File_Format)
 *  - https://github.com/Venomalia/AuroraLib.Compression
 *  - JSystem JKRDecomp / JKRArchive specification
 */

#include <cstddef>
#include <cstdint>
#include <vector>

namespace gcesfa::compression {

/**
 * @brief Checks if the provided buffer contains a valid Yaz0 header ('Yaz0').
 */
bool IsYaz0(const uint8_t* data, size_t size);

/**
 * @brief Checks if the provided vector contains a valid Yaz0 header ('Yaz0').
 */
bool IsYaz0(const std::vector<uint8_t>& data);

/**
 * @brief Reads the decompressed size in bytes from the Yaz0 header.
 */
uint32_t Yaz0DecompressedSize(const uint8_t* data, size_t size);

/**
 * @brief Reads the decompressed size in bytes from the Yaz0 header.
 */
uint32_t Yaz0DecompressedSize(const std::vector<uint8_t>& data);

/**
 * @brief Decompresses a Yaz0 compressed byte stream.
 *
 * @param src Pointer to input Yaz0 compressed data.
 * @param srcSize Size of the input buffer in bytes.
 * @return Decompressed bytes vector.
 * @throws std::runtime_error on invalid header, oversized buffer, or malformed stream.
 */
std::vector<uint8_t> DecompressYaz0(const uint8_t* src, size_t srcSize);

/**
 * @brief Decompresses a Yaz0 compressed byte vector.
 */
std::vector<uint8_t> DecompressYaz0(const std::vector<uint8_t>& data);

} // namespace gcesfa::compression

