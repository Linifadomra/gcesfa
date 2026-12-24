#include "gcesfa/progress.hpp"
#include "_progress_writer.hpp"

#include <fstream>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>

namespace gcesfa {

namespace {

constexpr std::string_view kProgressFileName = ".gcesfa";
constexpr std::string_view kCompleteLine     = "complete";
constexpr std::string_view kIncompleteLine   = "incomplete";
constexpr std::string_view kFailedOnKey      = "failed_on:";
constexpr std::string_view kLastSuccessKey   = "last_success:";

void StripTrailingCR(std::string& line)
{
    while (!line.empty() && line.back() == '\r')
    {
        line.pop_back();
    }
}

std::filesystem::path NormalizeDirectory(const std::filesystem::path& dir)
{
    if (dir.empty())
    {
        return {};
    }

    std::error_code ec;
    std::filesystem::path normalized = std::filesystem::weakly_canonical(dir, ec);
    if (ec || normalized.empty())
    {
        ec.clear();
        normalized = std::filesystem::absolute(dir, ec);
        if (ec || normalized.empty())
        {
            normalized = dir;
        }
    }

    normalized = normalized.lexically_normal();
    while (normalized.filename().empty() &&
           normalized.has_parent_path() &&
           normalized.parent_path() != normalized)
    {
        normalized = normalized.parent_path();
    }
    return normalized;
}

} // namespace

ProgressTracker& ProgressTracker::Instance()
{
    static ProgressTracker sInstance;
    return sInstance;
}

void ProgressTracker::Reset(const ProgressInformation& initial,
                            const std::filesystem::path& dir)
{
    auto normalizedDir = NormalizeDirectory(dir);
#if defined(GCESFA_ENABLE_THREADS) && GCESFA_ENABLE_THREADS
    std::lock_guard<std::mutex> lock(mMutex);
#endif
    mProgress = initial;
    mDirectory = std::move(normalizedDir);
}

void ProgressTracker::SetDirectory(const std::filesystem::path& dir)
{
    auto normalizedDir = NormalizeDirectory(dir);
#if defined(GCESFA_ENABLE_THREADS) && GCESFA_ENABLE_THREADS
    std::lock_guard<std::mutex> lock(mMutex);
#endif
    mDirectory = std::move(normalizedDir);
}

void ProgressTracker::UpdateSuccess(const std::filesystem::path& successFile)
{
#if defined(GCESFA_ENABLE_THREADS) && GCESFA_ENABLE_THREADS
    std::lock_guard<std::mutex> lock(mMutex);
#endif
    mProgress.status = SwapStatus::Incomplete;
    mProgress.lastSuccess = successFile;
    ++mProgress.processed;
}

void ProgressTracker::UpdateFailure(const std::filesystem::path& failedFile)
{
#if defined(GCESFA_ENABLE_THREADS) && GCESFA_ENABLE_THREADS
    std::lock_guard<std::mutex> lock(mMutex);
#endif
    mProgress.status = SwapStatus::Incomplete;
    ++mProgress.processed;
    if (mProgress.failedOn.empty()) {
        mProgress.failedOn = failedFile;
    }
}

void ProgressTracker::MarkComplete()
{
#if defined(GCESFA_ENABLE_THREADS) && GCESFA_ENABLE_THREADS
    std::lock_guard<std::mutex> lock(mMutex);
#endif
    mProgress.status = SwapStatus::Complete;
    mProgress.failedOn.clear();
}

ProgressInformation ProgressTracker::GetProgress() const
{
#if defined(GCESFA_ENABLE_THREADS) && GCESFA_ENABLE_THREADS
    std::lock_guard<std::mutex> lock(mMutex);
#endif
    return mProgress;
}

std::filesystem::path ProgressTracker::GetDirectory() const
{
#if defined(GCESFA_ENABLE_THREADS) && GCESFA_ENABLE_THREADS
    std::lock_guard<std::mutex> lock(mMutex);
#endif
    return mDirectory;
}

bool ProgressTracker::GetProgressFor(const std::filesystem::path& dir,
                                     ProgressInformation& out) const
{
    const auto normalizedDir = NormalizeDirectory(dir);
    if (normalizedDir.empty())
    {
        return false;
    }

#if defined(GCESFA_ENABLE_THREADS) && GCESFA_ENABLE_THREADS
    std::lock_guard<std::mutex> lock(mMutex);
#endif
    if (mDirectory.empty() || mDirectory != normalizedDir)
    {
        return false;
    }
    out = mProgress;
    return true;
}

ProgressInformation IsSwapped(const std::filesystem::path& dir)
{
    ProgressInformation inMem;
    if (ProgressTracker::Instance().GetProgressFor(dir, inMem) &&
        inMem.status != SwapStatus::NotStarted)
    {
        return inMem;
    }

    ProgressInformation info;
    const auto progressFile = dir / kProgressFileName;

    std::error_code ec;
    if (!std::filesystem::exists(progressFile, ec) || ec)
    {
        return info; // NotStarted
    }

    std::ifstream in(progressFile, std::ios::binary);
    if (!in)
    {
        return info; // unreadable -> treat as NotStarted
    }

    std::string line;
    if (std::getline(in, line))
    {
        StripTrailingCR(line);
        info.status = (line == kCompleteLine)
            ? SwapStatus::Complete
            : SwapStatus::Incomplete;
    }

    while (std::getline(in, line))
    {
        StripTrailingCR(line);
        if (line.rfind(kFailedOnKey, 0) == 0)
        {
            info.failedOn = line.substr(kFailedOnKey.size());
        }
        else if (line.rfind(kLastSuccessKey, 0) == 0)
        {
            info.lastSuccess = line.substr(kLastSuccessKey.size());
        }
    }

    return info;
}

void WriteProgressJournal(const std::filesystem::path& dir, const ProgressInformation& info)
{
    const auto progressFile = dir / kProgressFileName;
    const auto tempFile     = dir / (std::string(kProgressFileName) + ".tmp");

    {
        std::ofstream out(tempFile, std::ios::binary | std::ios::trunc);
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
    }

    std::error_code ec;
    std::filesystem::rename(tempFile, progressFile, ec);
    if (ec)
    {
        ec.clear();
        std::filesystem::remove(progressFile, ec);
        std::filesystem::rename(tempFile, progressFile, ec);
    }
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

namespace detail {

void WriteProgress(const std::filesystem::path& dir, const ProgressInformation& info)
{
    WriteProgressJournal(dir, info);
}

} // namespace detail

} // namespace gcesfa
