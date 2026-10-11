#pragma once

/**
 * @file csw.hpp
 *
 * Byte swapper for CSW (Controller Speaker Wave) files.
 *
 * References:
 *  - https://www.lumasworkshop.com/wiki/CSW_(File_Format)
 *  - SpkWave.cpp
 */

#include <cstddef>
#include <cstdint>

#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// Sound offset table (0x08 bytes).
struct CswSoundOffsetTable {
    uint32_t fileSize = 0;    ///< Size of the file in bytes
    uint32_t soundCount = 0;  ///< Amount of sounds
};

// Sound data (0x0C bytes).
struct CswSoundData {
    uint32_t waveSize = 0;   ///< Size of the wave data in bytes
    uint32_t loopStart = 0;  ///< Loop start in samples, 0xFFFF when there is no loop
    uint32_t loopEnd = 0;    ///< Loop end in samples, 0xFFFF when there is no loop
};

/// Swaps the sound offset table, every sound offset and every sound header.
void SwapCswInPlace(uint8_t* data, size_t size);

void RegisterCsw(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
