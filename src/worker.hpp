#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

#include "esfa/esfa.hpp"

namespace gcesfa::detail {

bool DecompressForParse(std::string_view format, std::vector<uint8_t>& bytes);

void RunWorker(
    const esfa::interface::Registry& registry,
    const std::vector<esfa::interface::AssetMeta>& catalog,
    const std::filesystem::path& in_dir,
    const std::filesystem::path& output_dir,
    std::atomic<std::size_t>& nextIndex,
    std::atomic<bool>& hasFailures);

} // namespace gcesfa::detail
