#include <algorithm>
#include <any>
#include <atomic>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

#include "esfa/processing/stream/file_stream.hpp"
#include "esfa/processing/stream/bounded_stream.hpp"

#include "gcesfa/gcesfa.hpp"
#include "gcesfa/search/search.hpp"
#include "gcesfa/progress.hpp"
#include "gcesfa/logger.hpp"

#include "gcesfa/formats/bti.hpp"
#include "gcesfa/formats/msm.hpp"
#include "gcesfa/formats/pdt.hpp"

#include "_progress_writer.hpp"

namespace gcesfa {

namespace {

unsigned SwapWorkerCount(std::size_t workItems)
{
    if (workItems <= 1)
    {
        return static_cast<unsigned>(workItems);
    }

    unsigned hw = std::thread::hardware_concurrency();
    if (hw == 0)
    {
        hw = 4;
    }

    return static_cast<unsigned>(std::min<std::size_t>(hw, workItems));
}

void SwapOneAsset(
    const esfa::interface::Registry& registry,
    const esfa::interface::AssetMeta& meta)
{
    auto fileStream =
        std::make_shared<esfa::stream::FileStream>(
            meta.sourceFile,
            esfa::stream::FileMode::Read);

    auto bounded =
        std::make_shared<esfa::stream::BoundedStream>(
            fileStream,
            meta.offset,
            meta.size);

    esfa::binary::Reader reader(bounded);
    reader.SetEndianness(esfa::bit::Endianness::Big);

    std::any ctx;
    auto asset = registry.Parse(meta.name, reader, meta, ctx);

    const auto tempFile =
        meta.sourceFile.string() + ".swap.tmp";

    auto outFileStream =
        std::make_shared<esfa::stream::FileStream>(
            tempFile,
            esfa::stream::FileMode::Write);

    auto outBounded =
        std::make_shared<esfa::stream::BoundedStream>(
            outFileStream,
            0,
            meta.size);

    esfa::binary::Writer writer(outBounded);
    writer.SetEndianness(esfa::bit::Endianness::Little);

    registry.Export(meta.name, writer, asset, ctx);
    writer.Close();

    std::filesystem::rename(tempFile, meta.sourceFile);
}

void SeedDoneFromLastSuccess(
    ProgressInformation& progress,
    const std::filesystem::path& dir,
    const std::vector<esfa::interface::AssetMeta>& catalog)
{
    if (!progress.done.empty() || progress.lastSuccess.empty())
    {
        return;
    }

    const auto successIt = std::find_if(
        catalog.begin(),
        catalog.end(),
        [&](const esfa::interface::AssetMeta& meta)
        {
            std::error_code ec;
            const auto rel =
                std::filesystem::relative(meta.sourceFile, dir, ec);

            return !ec && rel == progress.lastSuccess;
        });

    if (successIt == catalog.end())
    {
        return;
    }

    for (auto it = catalog.begin(); it != std::next(successIt); ++it)
    {
        std::error_code ec;
        const auto rel = std::filesystem::relative(it->sourceFile, dir, ec);
        if (!ec)
        {
            progress.done.insert(rel.generic_string());
        }
    }
}

} // namespace

std::vector<esfa::interface::AssetMeta> BuildAssetCatalog(
    esfa::interface::Registry& registry,
    const std::filesystem::path& dir,
    const gcesfa::search::SearchConfig config)
{
    std::vector<esfa::interface::AssetMeta> catalog;

    ProgressInformation progress = IsSwapped(dir);

    if (progress.status == SwapStatus::Complete)
    {
        return catalog; // nothing to do
    }

    gcesfa::search::search(config, registry, dir, catalog);

    return catalog;
}

void SwapAssets(
    const esfa::interface::Registry& registry,
    const std::filesystem::path& dir,
    const std::vector<esfa::interface::AssetMeta>& catalog)
{
    ProgressInformation progress = IsSwapped(dir);

    if (progress.status == SwapStatus::Complete)
    {
        return; // nothing to do
    }

    SeedDoneFromLastSuccess(progress, dir, catalog);

    if (!progress.failedOn.empty())
    {
        progress.done.erase(progress.failedOn.generic_string());
    }

    std::vector<std::size_t> pending;
    pending.reserve(catalog.size());

    for (std::size_t i = 0; i < catalog.size(); ++i)
    {
        std::error_code ec;
        const auto rel =
            std::filesystem::relative(catalog[i].sourceFile, dir, ec);
        if (ec)
        {
            pending.push_back(i);
            continue;
        }

        if (progress.done.contains(rel.generic_string()))
        {
            continue;
        }

        pending.push_back(i);
    }

    ProgressInformation cursor = progress;
    cursor.status = SwapStatus::Incomplete;
    detail::WriteProgress(dir, cursor);

    if (pending.empty())
    {
        cursor.status = SwapStatus::Complete;
        cursor.failedOn.clear();
        detail::WriteProgress(dir, cursor);
        return;
    }

    const unsigned workerCount = SwapWorkerCount(pending.size());

    gcesfa::log(
        gcesfa::LogLevel::Info,
        "[GCESFA] Swapping %zu asset(s) with %u thread(s)",
        pending.size(),
        workerCount);

    std::mutex progressMu;
    std::atomic<std::size_t> next{0};
    std::atomic<bool> stop{false};
    std::exception_ptr firstError;

    auto worker = [&]()
    {
        while (!stop.load(std::memory_order_relaxed))
        {
            const std::size_t slot = next.fetch_add(1, std::memory_order_relaxed);
            if (slot >= pending.size())
            {
                return;
            }
            if (stop.load(std::memory_order_relaxed))
            {
                return;
            }

            const std::size_t index = pending[slot];
            const auto& meta = catalog[index];
            const auto relSource =
                std::filesystem::relative(meta.sourceFile, dir);

            try
            {
                gcesfa::log(
                    gcesfa::LogLevel::Debug,
                    "[GCESFA] swapping '%s'",
                    meta.sourceFile.string().c_str());

                SwapOneAsset(registry, meta);

                {
                    std::lock_guard lock(progressMu);
                    cursor.lastSuccess = relSource;
                    cursor.failedOn.clear();
                    cursor.done.insert(relSource.generic_string());
                    detail::WriteProgress(dir, cursor);
                }
            }
            catch (...)
            {
                {
                    std::lock_guard lock(progressMu);
                    if (!firstError)
                    {
                        firstError = std::current_exception();
                        cursor.status = SwapStatus::Incomplete;
                        cursor.failedOn = relSource;
                        detail::WriteProgress(dir, cursor);
                    }
                }

                stop.store(true, std::memory_order_relaxed);

                std::error_code ec;
                std::filesystem::remove(
                    meta.sourceFile.string() + ".swap.tmp", ec);
                return;
            }
        }
    };

    std::vector<std::thread> threads;
    threads.reserve(workerCount);
    for (unsigned t = 0; t < workerCount; ++t)
    {
        threads.emplace_back(worker);
    }
    for (auto& thread : threads)
    {
        thread.join();
    }

    if (firstError)
    {
        std::rethrow_exception(firstError);
    }

    cursor.status = SwapStatus::Complete;
    cursor.failedOn.clear();
    detail::WriteProgress(dir, cursor);
}

void RegisterDefaultFormats(esfa::interface::Registry& registry)
{
    formats::RegisterBti(registry);
    formats::RegisterMsm(registry);
    formats::RegisterPdt(registry);
}

}
