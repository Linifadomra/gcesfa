#pragma once

#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

struct TplFile : esfa::interface::ParsedAsset {
    std::vector<uint8_t> data;  // Raw file data, will be swapped in-place
};

void RegisterTpl(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
