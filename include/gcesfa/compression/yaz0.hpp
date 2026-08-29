#pragma once

#include <cstdint>
#include <vector>

namespace gcesfa::compression {

bool IsYaz0(const std::vector<uint8_t>& data);

uint32_t Yaz0DecompressedSize(const std::vector<uint8_t>& data);

std::vector<uint8_t> Yaz0Decompress(const std::vector<uint8_t>& data);

} // namespace gcesfa::compression
