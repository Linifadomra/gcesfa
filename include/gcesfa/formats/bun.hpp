#pragma once

/**
 * @file bun.hpp
 *
 * Data model for the .bun bundle archive file format
 *
 * References:
 *  - https://pikmintkb.com/wiki/BUN_file
 */

#include <cstdint>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

struct BunItem {
    uint32_t type = 0;
    uint32_t size = 0;
    std::string name;
    std::vector<uint8_t> data;
};

class BunArchive : public esfa::interface::ParsedAsset {
public:
    std::vector<BunItem> items;
};

void RegisterBun(esfa::interface::Registry& registry);

}
