#pragma once

/**
 * @file bme.hpp
 *
 * Byte swapper for BME (Binary Melody) files.
 *
 * References:
 *  - https://www.lumasworkshop.com/wiki/BME_(File_Format)
 *  - AudMePlayer.cpp
 */

#include <cstddef>
#include <cstdint>

#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// Header (0x04 bytes).
struct BmeHeader {
    int32_t numEntries = 0;  ///< Amount N of entries
};

/// Swaps the entry count and every start offset in place.
void SwapBmeInPlace(uint8_t* data, size_t size);

void RegisterBme(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
