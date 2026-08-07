#pragma once

#include <filesystem>
#include <functional>
#include <any>
#include <utility>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::search {
    using matchFn = std::function<
        std::pair<bool, std::string>(std::filesystem::path& file)>;

    struct SearchConfig {
        matchFn match;
    };

    void search(
        const SearchConfig& config,
        const esfa::interface::Registry& registry,
        const std::string& dir,
        std::vector<esfa::interface::AssetMeta>& out
    );
}
