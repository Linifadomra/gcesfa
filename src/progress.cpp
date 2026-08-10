#include "gcesfa/progress.hpp"
#include "_progress_writer.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <vector>

namespace gcesfa {

namespace {

constexpr std::string_view kProgressFileName = ".gcesfa";
constexpr std::string_view kCompleteLine     = "complete";
constexpr std::string_view kIncompleteLine   = "incomplete";
constexpr std::string_view kFailedOnKey      = "failed_on:";
constexpr std::string_view kLastSuccessKey   = "last_success:";
constexpr std::string_view kDoneKey          = "done:";

} // namespace

ProgressInformation IsSwapped(const std::filesystem::path& dir)
{
    ProgressInformation info;

    const auto progressFile = dir / kProgressFileName;

    std::error_code ec;
    if (!std::filesystem::exists(progressFile, ec) || ec)
    {
        return info; // NotStarted
    }

    std::ifstream in(progressFile);
    if (!in)
    {
        return info; // unreadable -> treat as NotStarted
    }

    std::string line;
    if (std::getline(in, line))
    {
        info.status = (line == kCompleteLine)
            ? SwapStatus::Complete
            : SwapStatus::Incomplete;
    }

    while (std::getline(in, line))
    {
        if (line.rfind(kFailedOnKey, 0) == 0)
        {
            info.failedOn = line.substr(kFailedOnKey.size());
        }
        else if (line.rfind(kLastSuccessKey, 0) == 0)
        {
            info.lastSuccess = line.substr(kLastSuccessKey.size());
        }
        else if (line.rfind(kDoneKey, 0) == 0)
        {
            info.done.insert(line.substr(kDoneKey.size()));
        }
    }

    return info;
}

namespace detail {

void WriteProgress(const std::filesystem::path& dir, const ProgressInformation& info)
{
    const auto progressFile = dir / kProgressFileName;
    const auto tempFile     = dir / (std::string(kProgressFileName) + ".tmp");

    {
        std::ofstream out(tempFile, std::ios::trunc);
        if (!out)
        {
            throw std::runtime_error(
                "gcesfa: unable to write progress file: " + tempFile.string());
        }

        out << (info.status == SwapStatus::Complete ? kCompleteLine : kIncompleteLine) << '\n';

        if (!info.failedOn.empty())
        {
            out << kFailedOnKey << info.failedOn.generic_string() << '\n';
        }
        if (!info.lastSuccess.empty())
        {
            out << kLastSuccessKey << info.lastSuccess.generic_string() << '\n';
        }

        std::vector<std::string> doneSorted(info.done.begin(), info.done.end());
        std::sort(doneSorted.begin(), doneSorted.end());
        for (const auto& path : doneSorted)
        {
            out << kDoneKey << path << '\n';
        }
    }

    std::error_code ec;
    std::filesystem::rename(tempFile, progressFile, ec);
    if (ec)
    {
        std::filesystem::copy_file(
            tempFile, progressFile,
            std::filesystem::copy_options::overwrite_existing, ec);
        std::filesystem::remove(tempFile);
        if (ec)
        {
            throw std::runtime_error(
                "gcesfa: unable to commit progress file: " + progressFile.string());
        }
    }
}

} // namespace detail

} // namespace gcesfa
