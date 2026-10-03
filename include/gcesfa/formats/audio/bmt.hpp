#pragma once

/**
 * @file bmt.hpp
 *
 * Byte swapper for the BMT melody table, the chord table used by the
 * RhythmLib.
 *
 * @warning The bmt extension is shared with the J3D material table, which is
 * a J3D2 container. This melody table has no magic.
 *
 * References:
 *  - https://www.lumasworkshop.com/wiki/BMT_(Chords)_(File_Format)
 *  - AudMePlayer.cpp
 */

#include <cstddef>
#include <cstdint>

namespace gcesfa::formats {

// Header (0x10 bytes).
struct BmtHeader {
    int32_t melodyCount = 0;        ///< Melody count
    int32_t melodyInfoOffset = 0;   ///< Offset to the melody information
    int32_t melodyNamesOffset = 0;  ///< Offset to the melody names
    int32_t padding = 0;            ///< Likely padding
};

// Melody information entry (0x08 bytes), one per melody.
struct BmtMelodyInfo {
    uint8_t unknown00 = 0;    ///< Unknown, mostly 0x64
    uint8_t chordVolume = 0;  ///< Chord volume
    uint8_t unknown02 = 0;    ///< Unknown, always 0x40
    uint8_t unknown03 = 0;    ///< Unknown, mostly 0x0A
    uint16_t unknown04 = 0;   ///< Unknown, read as a word
    uint8_t unknown06 = 0;    ///< Unknown, mostly 0x00
    uint8_t unknown07 = 0;    ///< Unknown, mostly 0x00
};

/// Swaps the header, every melody information entry and the melody name
/// offsets in place.
void SwapBmtInPlace(uint8_t* data, size_t size);

} // namespace gcesfa::formats
