#pragma once

#include <filesystem>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa {

std::vector<esfa::interface::AssetMeta> BuildAssetCatalog(
    const std::filesystem::path& siphonOutputDir);

void RegisterDefaultFormats(esfa::interface::Registry& registry);

}
