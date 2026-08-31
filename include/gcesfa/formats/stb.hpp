#pragma once

#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

class StbFile : public esfa::interface::ParsedAsset {
public:
    std::vector<uint8_t> data;
};

void RegisterStb(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
