#include <algorithm>
#include <atomic>

#if GCESFA_ENABLE_THREADS
#include <cstring>
#include <filesystem>
#include <functional>
#include <limits>
#include <optional>
#include <thread>
#endif

#include "esfa/esfa.hpp"
#include "esfa/processing/stream/memory_stream.hpp"

#include "gcesfa/gcesfa.hpp"
#include "gcesfa/search/search.hpp"
#include "gcesfa/progress.hpp"
#include "gcesfa/logger.hpp"

#include "gcesfa/formats/formats.hpp"
#include "gcesfa/compression/gzip.hpp"
#include "gcesfa/compression/yaz0.hpp"
#include "gcesfa/context.hpp"

#include "_progress_writer.hpp"
#include "worker.hpp"

namespace gcesfa {

namespace {

using esfa::interface::AssetMeta;
using Catalog = std::vector<AssetMeta>;

std::optional<std::size_t> FindCatalogIndex(
    const Catalog& catalog,
    const std::filesystem::path& in_dir,
    const std::filesystem::path& rel)
{
    const auto it = std::find_if(catalog.begin(), catalog.end(),
        [&](const AssetMeta& meta)
        {
            std::error_code ec;
            const auto r = std::filesystem::relative(meta.sourceFile, in_dir, ec);
            return !ec && r == rel;
        });

    if (it == catalog.end())
        return std::nullopt;

    return static_cast<std::size_t>(std::distance(catalog.begin(), it));
}

std::size_t ResolveStartIndex(
    const Catalog& catalog,
    const std::filesystem::path& in_dir,
    ProgressInformation& progress)
{
    if (!progress.failedOn.empty())
    {
        if (auto idx = FindCatalogIndex(catalog, in_dir, progress.failedOn))
            return *idx; // retry the failed asset

        gcesfa::log(gcesfa::LogLevel::Warning,
            "[GCESFA] failed asset '%s' is no longer present in the asset catalog",
            progress.failedOn.string().c_str());
        progress.failedOn.clear();
    }

    if (!progress.lastSuccess.empty())
    {
        if (auto idx = FindCatalogIndex(catalog, in_dir, progress.lastSuccess))
            return *idx + 1;

        gcesfa::log(gcesfa::LogLevel::Warning,
            "[GCESFA] last successful asset '%s' is no longer present in the "
            "asset catalog; starting from the beginning",
            progress.lastSuccess.string().c_str());
    }

    return 0;
}

#if GCESFA_ENABLE_THREADS
unsigned int PickThreadCount(unsigned int requested, std::size_t remainingAssets)
{
    if (requested == 0)
    {
        requested = std::thread::hardware_concurrency();
        if (requested == 0)
            requested = 4;
    }
    const auto cap = static_cast<unsigned int>(std::max<std::size_t>(1, remainingAssets));
    return std::min(requested, cap);
}
#endif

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
    const std::filesystem::path& in_dir,
    const std::vector<esfa::interface::AssetMeta>& catalog,
    const std::filesystem::path& out_dir,
    unsigned int num_threads)
{
    // TODO: copy unswapped files when out_dir != in_dir
    const auto output_dir = out_dir.empty() ? in_dir : out_dir;

    ProgressInformation progress = IsSwapped(output_dir);
    if (progress.status == SwapStatus::Complete) return;

    const std::size_t startIndex = ResolveStartIndex(catalog, in_dir, progress);

    ProgressInformation cursor = progress;
    cursor.status = SwapStatus::Incomplete;
    cursor.processed = startIndex;
    cursor.total = catalog.size();
    ProgressTracker::Instance().Reset(cursor, output_dir);
    struct TrackerDirectoryGuard
    {
        ~TrackerDirectoryGuard() { ProgressTracker::Instance().SetDirectory({}); }
    } trackerDirGuard;
    WriteProgressJournal(output_dir, cursor);

    std::atomic<std::size_t> nextIndex(startIndex);
    std::atomic<bool> hasFailures(false);

#if GCESFA_ENABLE_THREADS
    const std::size_t remaining =
        startIndex < catalog.size() ? catalog.size() - startIndex : 0;

    const unsigned int threadCount = PickThreadCount(num_threads, remaining);

    std::vector<std::thread> workers;
    workers.reserve(threadCount);
    for (unsigned int t = 0; t < threadCount; ++t)
    {
        workers.emplace_back(detail::RunWorker,
                            std::cref(registry), std::cref(catalog),
                            std::cref(in_dir), std::cref(output_dir),
                            std::ref(nextIndex), std::ref(hasFailures));
    }

    for (auto& t : workers) {
        if (t.joinable()) {
            t.join();
        }
    }
#else
    (void)num_threads;
    detail::RunWorker(registry, catalog, in_dir, output_dir, nextIndex, hasFailures);
#endif

    const bool succeeded = !hasFailures.load(std::memory_order_relaxed);
    ProgressInformation finalProgress = ProgressTracker::Instance().GetProgress();
    if (succeeded)
    {
        finalProgress.status = SwapStatus::Complete;
        finalProgress.failedOn.clear();
    }

    // Write a batch journal only on completion or failure
    WriteProgressJournal(output_dir, finalProgress);
    if (succeeded)
    {
        ProgressTracker::Instance().MarkComplete();
    }

    if (hasFailures) {
        throw std::runtime_error("one or more assets failed to swap");
    }
}

void RegisterDefaultFormats(esfa::interface::Registry& registry)
{
    formats::RegisterAll(registry);
}

void InMemorySwap(
    const esfa::interface::Registry& registry,
    const std::string& format,
    void* data,
    std::size_t size)
{
    std::vector<uint8_t> result = InMemorySwapAlloc(registry, format, data, size);

    if (result.size() != size) {
        throw std::runtime_error(
            "InMemorySwap: output size does not match input size (in " +
            std::to_string(size) + ", out " + std::to_string(result.size()) + ")");
    }

    std::memcpy(data, result.data(), result.size());
}

namespace {

std::vector<uint8_t> SwapBufferInternal(
    const esfa::interface::Registry& registry,
    const std::string& format,
    const std::filesystem::path& sourceFile,
    std::vector<uint8_t>&& input)
{
    esfa::Processor processor(registry);
    std::any ctx = GcContext{ const_cast<esfa::interface::Registry*>(&registry) };

    AssetMeta meta;
    meta.sourceFile = sourceFile;
    meta.name = format;
    meta.offset = 0;
    meta.size = static_cast<uint32_t>(input.size());

    auto inStream = std::make_shared<esfa::stream::MemoryStream>(std::move(input));
    auto asset = processor.ParseAsset(format, inStream, meta, ctx, esfa::bit::Endianness::Big);

    auto outStream = std::make_shared<esfa::stream::MemoryStream>();
    processor.ExportAsset(format, std::move(asset), outStream, ctx,
                          esfa::bit::Endianness::Native,
                          std::numeric_limits<uint64_t>::max());

    return outStream->GetBuffer();
}

} // namespace

std::vector<uint8_t> InMemorySwapAlloc(
    const esfa::interface::Registry& registry,
    const std::string& format,
    const void* data,
    std::size_t size)
{
    std::vector<uint8_t> src(
        static_cast<const uint8_t*>(data),
        static_cast<const uint8_t*>(data) + size);
    return SwapBufferInternal(registry, format, {}, std::move(src));
}

std::string IdentifyFormat(
    const esfa::interface::Registry& registry,
    const std::filesystem::path& path)
{
    auto ext = path.extension().string();
    if (ext.size() <= 1) {
        return {};
    }

    std::string id = ext.substr(1);
    if (!registry.ContainsReader(id) || !registry.ContainsWriter(id)) {
        return {};
    }

    return id;
}

bool TryInMemorySwap(
    const esfa::interface::Registry& registry,
    const std::filesystem::path& path,
    std::vector<uint8_t>& buffer)
{
    const std::string format = IdentifyFormat(registry, path);
    if (format.empty()) {
        return false;
    }

    if (buffer.size() >= 16 && compression::IsYaz0(buffer.data(), 16)) {
        buffer = compression::DecompressYaz0(buffer.data(), buffer.size());
    } else if (buffer.size() >= 2 && compression::IsGzip(buffer.data(), buffer.size())) {
        buffer = compression::DecompressGzip(buffer.data(), buffer.size());
    }

    buffer = SwapBufferInternal(registry, format, path, std::move(buffer));
    return true;
}

} // namespace gcesfa
