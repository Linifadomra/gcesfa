#pragma once

#include "gcesfa/progress.hpp"

namespace gcesfa::detail {

void WriteProgress(const std::filesystem::path& dir, const ProgressInformation& info);

} // namespace gcesfa::detail
