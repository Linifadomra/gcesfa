#pragma once

/**
 * @file canm.hpp
 *
 * In place byte swapper for camera animation files (CANM / CKAN).
 */

#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// Camera animation header (0x08 bytes).
struct CanmHeader {
    uint32_t magic = 0;  ///< 'ANDO' file identifier
    uint32_t type = 0;   ///< Four-character camera animation type
};

class CanmFile : public esfa::interface::ParsedAsset {
public:
    std::vector<uint8_t> data;  ///<@nodoc
};

void RegisterCanm(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
