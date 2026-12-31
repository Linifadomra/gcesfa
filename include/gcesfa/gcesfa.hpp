#pragma once

#include <filesystem>
#include <functional>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "gcesfa/search/search.hpp"

namespace gcesfa {

// bump when swap behaviour changes so consumers know to re-extract
constexpr int kSwapSchemaVersion = 21;

std::vector<esfa::interface::AssetMeta> BuildAssetCatalog(
    esfa::interface::Registry& registry,
    const std::filesystem::path& dir,
    const gcesfa::search::SearchConfig config
);

void RegisterDefaultFormats(esfa::interface::Registry& registry);

void SwapAssets(
    const esfa::interface::Registry& registry,
    const std::filesystem::path& in_dir,
    const std::vector<esfa::interface::AssetMeta>& catalog,
    const std::filesystem::path& out_dir = {},
    unsigned int num_threads = 0
);

void InMemorySwap(
    const esfa::interface::Registry& registry,
    const std::string& format,
    void* data,
    std::size_t size);

std::vector<uint8_t> InMemorySwapAlloc(
    const esfa::interface::Registry& registry,
    const std::string& format,
    const void* data,
    std::size_t size);

std::string IdentifyFormat(
    const esfa::interface::Registry& registry,
    const std::filesystem::path& path);

bool TryInMemorySwap(
    const esfa::interface::Registry& registry,
    const std::filesystem::path& path,
    std::vector<uint8_t>& buffer);

}
