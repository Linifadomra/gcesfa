#pragma once

#include <filesystem>

namespace gcesfa {

enum class SwapStatus
{
    NotStarted, // no .gcesfa file present in the target directory
    Incomplete, // a run was started and did not finish cleanly
    Complete,   // the last run finished successfully
};

struct ProgressInformation
{
    SwapStatus status = SwapStatus::NotStarted;
    std::filesystem::path failedOn;    // empty if no failure recorded
    std::filesystem::path lastSuccess; // empty if nothing has succeeded yet
};

ProgressInformation IsSwapped(const std::filesystem::path& dir);

} // namespace gcesfa
