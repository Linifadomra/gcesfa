#pragma once

/**
 * @file canm.hpp
 *
 * In place byte swapper for camera animation files (CANM / CKAN).
 *
 * The file starts with the 'ANDO' magic and a four character type, and every
 * field after that is a 32 bit word (header fields, frame info, value table).
 */

#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

class CanmFile : public esfa::interface::ParsedAsset {
public:
    std::vector<uint8_t> data;
};

void RegisterCanm(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
