#pragma once

#include <cstddef>
#include <filesystem>
#if defined(GCESFA_ENABLE_THREADS) && GCESFA_ENABLE_THREADS
#include <mutex>
#endif
#include <string>

namespace gcesfa {

enum class SwapStatus
{
    NotStarted, // no progress record / journal present
    Incomplete, // a run was started and did not finish cleanly or failed
    Complete,   // the last run finished successfully
};

struct ProgressInformation
{
    SwapStatus status = SwapStatus::NotStarted;
    std::filesystem::path failedOn;    // empty if no failure recorded
    std::filesystem::path lastSuccess; // empty if nothing has succeeded yet
    std::size_t processed = 0;
    std::size_t total = 0;
};

// Thread-safe (when threads enabled) in-memory progress tracker
class ProgressTracker
{
public:
    static ProgressTracker& Instance();

    void Reset(const ProgressInformation& initial = {},
               const std::filesystem::path& dir = {});
    void SetDirectory(const std::filesystem::path& dir);
    void UpdateSuccess(const std::filesystem::path& successFile);
    void UpdateFailure(const std::filesystem::path& failedFile);
    void MarkComplete();
    ProgressInformation GetProgress() const;
    std::filesystem::path GetDirectory() const;
    bool GetProgressFor(const std::filesystem::path& dir, ProgressInformation& out) const;

private:
    ProgressTracker() = default;
#if defined(GCESFA_ENABLE_THREADS) && GCESFA_ENABLE_THREADS
    mutable std::mutex mMutex;
#endif
    ProgressInformation mProgress;
    std::filesystem::path mDirectory;
};

ProgressInformation IsSwapped(const std::filesystem::path& dir);
void WriteProgressJournal(const std::filesystem::path& dir, const ProgressInformation& info);

} // namespace gcesfa
