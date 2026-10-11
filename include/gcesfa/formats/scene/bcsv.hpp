#pragma once

/** @nodoc */

#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

class BcsvFile : public esfa::interface::ParsedAsset {
public:
    std::vector<uint8_t> data;
};

void RegisterBcsv(esfa::interface::Registry& registry);

/// BCSV has no magic, the entry data must start
/// right after the field table and every field must fit inside its entry.
bool LooksLikeBcsv(const uint8_t* data, size_t size);

} // namespace gcesfa::formats
