#pragma once

/**
 * @file bct.hpp
 *
 * Byte swapper for BCT (Binary Controller Sound Table) files.
 *
 * Super Mario Galaxy and Galaxy 2 each ship a single BCT, spktable.bct inside
 * AudioRes/SpkRes/SpkRes.arc. It is linked to the matching csw wave bank.
 *
 * References:
 *  - https://www.lumasworkshop.com/wiki/BCT_(File_Format)
 *  - SpkTable.cpp
 */

#include <cstddef>
#include <cstdint>

#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// Header (0x10 bytes).
struct BctHeader {
    uint32_t soundCount = 0;            ///< Sounds count
    uint32_t parameterTableOffset = 0;  ///< Offset to the parameter table
    uint32_t nameTableOffset = 0;       ///< Offset to the name table
    uint32_t unknown0C = 0;             ///< Unknown, written at runtime by SpkTable::setResource
};

// Parameter table entry (0x08 bytes).
struct BctParameter {
    uint16_t soundIndex = 0;  ///< Index of the sound
    uint8_t unknown02 = 0;    ///< Unknown
    uint8_t unknown03 = 0;    ///< Unknown
    uint16_t unknown04 = 0;   ///< Unknown, perhaps volume
    uint16_t padding = 0;     ///< Padding
};

/// Swaps the header, every parameter entry and the name offsets in place.
void SwapBctInPlace(uint8_t* data, size_t size);

void RegisterBct(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
