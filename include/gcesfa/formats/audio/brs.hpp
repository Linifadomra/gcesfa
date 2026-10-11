#pragma once

/**
 * @file brs.hpp
 *
 * Byte swapper for BRS (Binary Remix Sequence) files.
 *
 * References:
 *  - https://www.lumasworkshop.com/wiki/BRS_(File_Format)
 *  - AudRemixMgr.cpp
 */

#include <cstddef>
#include <cstdint>

#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// Sequence header (0x08 bytes), one per sequence.
struct BrsSequenceHeader {
    uint32_t trackCount = 0;  ///< Number of tracks in the sequence
    uint32_t noteCount = 0;   ///< Number of keys stored per track
};

// Instrument (0x04 bytes).
struct BrsInstrument {
    uint16_t unused = 0;   ///< Not used
    uint8_t bank = 0;      ///< Bank number
    uint8_t program = 0;   ///< Program number
};

// Key (0x10 bytes), one per note of a track.
struct BrsKey {
    int32_t key = 0;       ///< Key, 0x00 is C-1 and 0x7F is G9, -1 means none
    int32_t velocity = 0;  ///< Velocity, 0 to 127
    int32_t duration = 0;  ///< Duration in ticks
    int32_t delay = 0;     ///< Delay in ticks
};

/// Swaps the sequence count, the offsets and the header, unknown section,
/// instrument and keys of every sequence in place.
void SwapBrsInPlace(uint8_t* data, size_t size);

void RegisterBrs(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
