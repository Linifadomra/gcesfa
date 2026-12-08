#pragma once

/**
 * @file bnr.hpp
 *
 * Data model and reader/writer for GameCube opening banner (.bnr) files.
 *
 * References:
 *  - https://www.gc-forever.com/yagcd/chap14.html#sec14.1
 */

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

constexpr uint32_t kBnrWidth = 96;        ///< Banner image width in pixels
constexpr uint32_t kBnrHeight = 32;       ///< Banner image height in pixels
constexpr size_t kBnrImageBytes = 0x1800; ///< RGB5A3 96x32 image payload size in bytes

// Localized metadata block.
struct BnrMeta {
    std::string shortName;   ///< Short game title (0x20 bytes)
    std::string shortMaker;  ///< Short developer/publisher name (0x20 bytes)
    std::string longName;    ///< Full game title (0x40 bytes)
    std::string longMaker;   ///< Full developer/publisher name (0x40 bytes)
    std::string description; ///< Game description (0x80 bytes)
};

// Top-Level Asset Representation for .bnr files.
class BnrFile : public esfa::interface::ParsedAsset {
public:
    uint32_t magic = 0x424E5231u;     ///< Magic identifier 'BNR1' or 'BNR2'
    std::array<uint8_t, 28> padding{};///< Reserved header padding (28 bytes)
    std::vector<uint8_t> imageData;   ///< Tiled RGB5A3 96x32 banner image (0x1800 bytes)
    std::vector<BnrMeta> entries;     ///< Localized metadata entries
};

void RegisterBnr(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
