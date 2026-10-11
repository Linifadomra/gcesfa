#pragma once

/**
 * @file cit.hpp
 *
 * Byte swapper for CIT files, the chord tables used by the RhythmLib music
 * system.
 *
 * References:
 *  - https://www.lumasworkshop.com/wiki/CIT_(File_Format)
 *  - AudChordInfo.cpp
 */

#include <cstddef>
#include <cstdint>

#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// Header (0x10 bytes).
struct CitHeader {
    int32_t padding = 0;     ///< Padding
    char magic[4] = {};      ///< File magic, "CITS"
    int32_t fileLength = 0;  ///< File length
    int16_t chordCount = 0;  ///< Chord count
    int16_t scaleCount = 0;  ///< Scale pair count
};

// Scale pair (0x08 bytes).
struct CitScalePair {
    int32_t scaleA = 0;  ///< Scale A pointer
    int32_t scaleB = 0;  ///< Scale B pointer
};

/// Swaps the header, the chord and scale pair offsets and every scale pair.
void SwapCitInPlace(uint8_t* data, size_t size);

void RegisterCit(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
