#pragma once

/**
 * @file bun.hpp
 *
 * Data model for the .bun and .anm bundle archive file format.
 * Used in Pikmin for packing assets with mock-directory paths.
 *
 * References:
 *  - https://pikmintkb.com/wiki/BUN_file
 *
 * All multi-byte integers in file streams are big-endian.
 */

#include <cstdint>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// File Header (0x04 bytes).
struct BunHeader
{
    uint32_t fileCount = 0; ///< Number of enclosed file entries
};

// File Entry Fixed Sub-header (0x0C bytes).
struct BunItemHeader
{
    uint32_t type       = 0; ///< File content indicator (0 for PCR, 1 for BTI, 2 for DCA, 3 for DCK)
    uint32_t size       = 0; ///< Enclosed file data size in bytes
    uint32_t nameLength = 0; ///< Mock-directory path string length in bytes
};

// Enclosed File Entry.
struct BunItem
{
    uint32_t type = 0;         ///< File content indicator (0 for PCR, 1 for BTI, 2 for DCA, 3 for DCK)
    uint32_t size = 0;         ///< Enclosed file data size in bytes
    std::string name;          ///< Mock-directory file path string
    std::vector<uint8_t> data; ///< Enclosed binary file payload
};

// Top-Level Asset Representation for .bun and .anm files.
class BunArchive : public esfa::interface::ParsedAsset
{
public:
    std::vector<BunItem> items; ///< List of enclosed file entries
};

void RegisterBun(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
