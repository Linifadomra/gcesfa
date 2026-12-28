#pragma once

#include <filesystem>
#include <functional>
#include <any>
#include <utility>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include <string_view>

namespace gcesfa::search {
    using matchResult = std::pair<bool, std::string>;
    using matchFn = std::function<
        matchResult(std::string_view path)>;
    using excludeFn = std::function<
        bool(std::string_view path)>;

    struct SearchConfig {
        matchFn match;
        excludeFn exclude;
    };

    void search(
        const SearchConfig& config,
        const esfa::interface::Registry& registry,
        const std::filesystem::path& dir,
        std::vector<esfa::interface::AssetMeta>& out
    );
}
