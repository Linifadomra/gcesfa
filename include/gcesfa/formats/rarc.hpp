#pragma once

#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

class RarcArchive : public esfa::interface::ParsedAsset
{
public:
    std::vector<uint8_t> data;
    bool                 wasYaz0 = false;
};

void RegisterRarc(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
