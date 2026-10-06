#pragma once

#include <atomic>
#include <cstddef>
#include <filesystem>
#include <vector>

#include "esfa/esfa.hpp"

namespace gcesfa::detail {

void RunWorker(
    const esfa::interface::Registry& registry,
    const std::vector<esfa::interface::AssetMeta>& catalog,
    const std::filesystem::path& in_dir,
    const std::filesystem::path& output_dir,
    std::atomic<std::size_t>& nextIndex,
    std::atomic<bool>& hasFailures);

} // namespace gcesfa::detail
