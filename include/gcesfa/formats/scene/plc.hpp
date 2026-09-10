#pragma once

/**
 * @file plc.hpp
 *
 * In place byte swapper for JSystem background polygon code tables (dBgPlc).
 *
 * References:
 *  - d/d_bg_plc.h, d/d_bg_pc.h
 *
 * All multi-byte integers in file streams are big-endian.
 */

#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

constexpr uint32_t kPlcMagic = 0x53504C43u; ///< Magic identifier 'SPLC'
constexpr uint16_t kPlcCodeSize = 0x14u;    ///< Size of each polygon code entry in bytes

// PLC File Header (0x08 bytes).
struct PlcHeader {
    uint32_t magic = kPlcMagic;             ///< Magic identifier 'SPLC'
    uint16_t codeSize = kPlcCodeSize;       ///< Entry size, always 0x14
    uint16_t entryCount = 0;                ///< Number of polygon code entries
};

// Polygon code entry (0x14 bytes), one per collision polygon.
struct PlcEntry {
    uint32_t code0 = 0;                     ///< Exit, poly attributes, surface flags
    uint32_t code1 = 0;                     ///< Link number, wall and ground codes
    uint32_t code2 = 0;                     ///< Camera and path routing
    uint32_t code3 = 0;                     ///< Reserved in retail tables
    uint32_t code4 = 0;                     ///< Room, sound group, water and room info
};

// Top-Level Asset Representation for .plc files.
class PlcFile : public esfa::interface::ParsedAsset {
public:
    PlcHeader header;                       ///< Parsed file header (magic, entry size, count)
    std::vector<PlcEntry> entries;          ///< Polygon code entries
    std::vector<uint8_t> trailing;          ///< Trailing padding following the entry table
};

void RegisterPlc(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
