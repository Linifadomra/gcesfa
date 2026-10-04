#include <algorithm>
#include <atomic>
#include <fstream>
#include <limits>
#include <thread>

#include "esfa/esfa.hpp"
#include "esfa/processing/stream/file_stream.hpp"
#include "esfa/processing/stream/bounded_stream.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "esfa/processing/stream/memory_view_stream.hpp"

#include "gcesfa/gcesfa.hpp"
#include "gcesfa/search/search.hpp"
#include "gcesfa/progress.hpp"
#include "gcesfa/logger.hpp"
#include "gcesfa/compression/yaz0.hpp"

#include "gcesfa/formats/formats.hpp"
#include "gcesfa/context.hpp"
#include "gcesfa/utils/error_utils.hpp"
#include "gcesfa/utils/mmap.hpp"

#include "_progress_writer.hpp"

namespace gcesfa {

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
    // TODO: split responsibilities, copy unswapped files when out_dir != in_dir
    const auto output_dir =
        out_dir.empty() ? in_dir : out_dir;

    ProgressInformation progress = IsSwapped(output_dir);

    if (progress.status == SwapStatus::Complete)
    {
        return;
    }

    std::size_t startIndex = 0;

    if (!progress.failedOn.empty())
    {
        const auto failedIt = std::find_if(
            catalog.begin(),
            catalog.end(),
            [&](const esfa::interface::AssetMeta& meta)
            {
                std::error_code ec;
                const auto rel =
                    std::filesystem::relative(
                        meta.sourceFile,
                        in_dir,
                        ec);

                return !ec && rel == progress.failedOn;
            });

        if (failedIt != catalog.end())
        {
            startIndex =
                static_cast<std::size_t>(
                    std::distance(catalog.begin(), failedIt));
        }
        else
        {
            if (!progress.lastSuccess.empty())
            {
                const auto successIt = std::find_if(
                    catalog.begin(),
                    catalog.end(),
                    [&](const esfa::interface::AssetMeta& meta)
                    {
                        std::error_code ec;
                        const auto rel =
                            std::filesystem::relative(
                                meta.sourceFile,
                                in_dir,
                                ec);

                        return !ec && rel == progress.lastSuccess;
                    });

                if (successIt != catalog.end())
                {
                    startIndex =
                        static_cast<std::size_t>(
                            std::distance(catalog.begin(), successIt)) + 1;

                    gcesfa::log(
                        gcesfa::LogLevel::Warning,
                        "[GCESFA] failed asset '%s' is no longer present\n"
                        "      in the asset catalog; resuming after '%s'",
                        progress.failedOn.string().c_str(),
                        progress.lastSuccess.string().c_str());
                }
                else
                {
                    gcesfa::log(
                        gcesfa::LogLevel::Warning,
                        "[GCESFA] failed asset '%s' and last successful\n"
                        "      asset '%s' are no longer present in the asset catalog\n"
                        "      starting from the beginning",
                        progress.failedOn.string().c_str(),
                        progress.lastSuccess.string().c_str());
                }
            }
            else
            {
                gcesfa::log(
                    gcesfa::LogLevel::Warning,
                    "[GCESFA] failed asset '%s' is no longer present\n"
                    "      in the asset catalog; starting from the beginning",
                    progress.failedOn.string().c_str());
            }
            progress.failedOn.clear();
        }
    }
    else if (!progress.lastSuccess.empty())
    {
        const auto successIt = std::find_if(
            catalog.begin(),
            catalog.end(),
            [&](const esfa::interface::AssetMeta& meta)
            {
                std::error_code ec;
                const auto rel =
                    std::filesystem::relative(
                        meta.sourceFile,
                        in_dir,
                        ec);

                return !ec && rel == progress.lastSuccess;
            });

        if (successIt != catalog.end())
        {
            startIndex =
                static_cast<std::size_t>(
                    std::distance(catalog.begin(), successIt)) + 1;
        }
        else
        {
            gcesfa::log(
                gcesfa::LogLevel::Warning,
                "[GCESFA] last successful asset '%s' is no longer "
                "present in the asset catalog; starting from the beginning",
                progress.lastSuccess.string().c_str());
        }
    }

    ProgressInformation cursor = progress;
    cursor.status = SwapStatus::Incomplete;
    ProgressTracker::Instance().Reset(cursor);
    WriteProgressJournal(output_dir, cursor);

    if (num_threads == 0) {
        num_threads = std::thread::hardware_concurrency();
        if (num_threads == 0) {
            num_threads = 4;
        }
    }

    const std::size_t remainingAssets = (startIndex < catalog.size()) ? (catalog.size() - startIndex) : 0;
    const unsigned int actualThreads = std::min<unsigned int>(num_threads, static_cast<unsigned int>(std::max<std::size_t>(1, remainingAssets)));

    std::atomic<std::size_t> nextIndex(startIndex);
    std::atomic<bool> hasFailures(false);

    auto worker = [&]() {
        esfa::Processor processor(registry);

        // 4MB per-thread scratch buffer for bump allocations
        constexpr std::size_t kScratchBufferSize = 4 * 1024 * 1024;
        std::vector<std::byte> scratchBuffer(kScratchBufferSize);

        while (true) {
            std::size_t i = nextIndex.fetch_add(1);
            if (i >= catalog.size()) {
                break;
            }

            // Reset PMR scratch bump allocator per asset
            std::pmr::monotonic_buffer_resource memResource(
                scratchBuffer.data(), scratchBuffer.size(),
                std::pmr::null_memory_resource());

            const auto& meta = catalog[i];
            const auto& format = meta.name;

            const auto relSource =
                std::filesystem::relative(
                    meta.sourceFile,
                    in_dir);

            const auto destFile =
                output_dir / relSource;

            try
            {
                gcesfa::log(
                    gcesfa::LogLevel::Debug,
                    "[GCESFA] [%zu/%zu] swapping '%s' -> '%s' (size %u)",
                    i + 1, catalog.size(),
                    meta.sourceFile.string().c_str(),
                    destFile.string().c_str(),
                    meta.size);

                std::any ctx = GcContext{ const_cast<esfa::interface::Registry*>(&registry), &memResource };

                std::shared_ptr<esfa::interface::ParsedAsset> asset;

                std::error_code ec;
                std::shared_ptr<utils::MemoryMapping> mapping;
                if (std::filesystem::is_regular_file(meta.sourceFile, ec) && meta.size > 0) {
                    try {
                        auto m = std::make_shared<utils::MemoryMapping>(meta.sourceFile, meta.offset, meta.size);
                        if (m->IsValid()) {
                            mapping = std::move(m);
                        }
                    } catch (...) {}
                }

                if (mapping) {
                    auto span = mapping->GetSpan();
                    if (span.size() >= 16 && compression::IsYaz0(span.data(), 16)) {
                        std::vector<uint8_t> decompressed = compression::DecompressYaz0(span.data(), span.size());
                        auto memStream = std::make_shared<esfa::stream::MemoryStream>(std::move(decompressed));

                        esfa::interface::AssetMeta decompMeta = meta;
                        decompMeta.offset = 0;
                        decompMeta.size = static_cast<uint32_t>(memStream->GetBuffer().size());

                        asset = processor.ParseAsset(
                            format,
                            memStream,
                            decompMeta,
                            ctx,
                            esfa::bit::Endianness::Big);
                    } else {
                        auto viewStream = std::make_shared<esfa::stream::MemoryViewStream>(span);
                        asset = processor.ParseAsset(
                            format,
                            viewStream,
                            meta,
                            ctx,
                            esfa::bit::Endianness::Big);
                    }
                } else {
                    auto fileStream = std::make_shared<esfa::stream::FileStream>(
                        meta.sourceFile, esfa::stream::FileMode::Read);
                    auto bounded = std::make_shared<esfa::stream::BoundedStream>(
                        fileStream, meta.offset, meta.size);

                    if (meta.size >= 16) {
                        uint8_t header[16];
                        bounded->Read(reinterpret_cast<char*>(header), sizeof(header));
                        bounded->Seek(0, esfa::stream::SeekOffsetType::Start);

                        if (compression::IsYaz0(header, sizeof(header))) {
                            std::vector<uint8_t> compressed(meta.size);
                            bounded->Read(reinterpret_cast<char*>(compressed.data()), meta.size);

                            std::vector<uint8_t> decompressed = compression::DecompressYaz0(compressed);
                            auto memStream = std::make_shared<esfa::stream::MemoryStream>(std::move(decompressed));

                            esfa::interface::AssetMeta decompMeta = meta;
                            decompMeta.offset = 0;
                            decompMeta.size = static_cast<uint32_t>(memStream->GetBuffer().size());

                            asset = processor.ParseAsset(
                                format,
                                memStream,
                                decompMeta,
                                ctx,
                                esfa::bit::Endianness::Big);
                        } else {
                            asset = processor.ParseAsset(
                                format,
                                bounded,
                                meta,
                                ctx,
                                esfa::bit::Endianness::Big);
                        }
                    } else {
                        asset = processor.ParseAsset(
                            format,
                            bounded,
                            meta,
                            ctx,
                            esfa::bit::Endianness::Big);
                    }

                    bounded.reset();
                    fileStream->Close();
                    fileStream.reset();
                }

                // Direct streaming export to destination file
                processor.ExportAsset(
                    format,
                    std::move(asset),
                    destFile,
                    ctx,
                    esfa::bit::Endianness::Native,
                    meta.maxOutputSize.value_or(std::numeric_limits<uint64_t>::max()));

                gcesfa::log(
                    gcesfa::LogLevel::Debug,
                    "[GCESFA] [%zu/%zu] successfully swapped '%s'",
                    i + 1, catalog.size(),
                    meta.sourceFile.string().c_str());
            }
            catch (const std::exception& e)
            {
                std::string fourccStr = "<unknown>";
                try {
                    std::ifstream peekFile(meta.sourceFile, std::ios::binary);
                    if (peekFile) {
                        peekFile.seekg(meta.offset);
                        uint8_t hdr[4] = {0};
                        peekFile.read(reinterpret_cast<char*>(hdr), 4);
                        std::streamsize readBytes = peekFile.gcount();
                        if (readBytes > 0) {
                            fourccStr = utils::FormatFourCCFromBytes(hdr, static_cast<size_t>(readBytes));
                        }
                    }
                } catch (...) {}

                gcesfa::log(
                    gcesfa::LogLevel::Error,
                    "[GCESFA] [%zu/%zu] failed swapping (format: '%s', path: '%s', offset: 0x%X (%u), FourCC: %s): %s",
                    i + 1, catalog.size(),
                    format.c_str(),
                    meta.sourceFile.string().c_str(),
                    meta.offset, meta.offset,
                    fourccStr.c_str(),
                    e.what());

                ProgressTracker::Instance().UpdateFailure(relSource);
                hasFailures.store(true, std::memory_order_relaxed);
                continue;
            }
            catch (...)
            {
                std::string fourccStr = "<unknown>";
                try {
                    std::ifstream peekFile(meta.sourceFile, std::ios::binary);
                    if (peekFile) {
                        peekFile.seekg(meta.offset);
                        uint8_t hdr[4] = {0};
                        peekFile.read(reinterpret_cast<char*>(hdr), 4);
                        std::streamsize readBytes = peekFile.gcount();
                        if (readBytes > 0) {
                            fourccStr = utils::FormatFourCCFromBytes(hdr, static_cast<size_t>(readBytes));
                        }
                    }
                } catch (...) {}

                gcesfa::log(
                    gcesfa::LogLevel::Error,
                    "[GCESFA] [%zu/%zu] failed swapping (format: '%s', path: '%s', offset: 0x%X (%u), FourCC: %s): unknown error",
                    i + 1, catalog.size(),
                    format.c_str(),
                    meta.sourceFile.string().c_str(),
                    meta.offset, meta.offset,
                    fourccStr.c_str());

                ProgressTracker::Instance().UpdateFailure(relSource);
                hasFailures.store(true, std::memory_order_relaxed);
                continue;
            }

            ProgressTracker::Instance().UpdateSuccess(relSource);
        }
    };

    std::vector<std::thread> workers;
    workers.reserve(actualThreads);
    for (unsigned int t = 0; t < actualThreads; ++t) {
        workers.emplace_back(worker);
    }

    for (auto& t : workers) {
        if (t.joinable()) {
            t.join();
        }
    }

    if (!hasFailures.load(std::memory_order_relaxed)) {
        ProgressTracker::Instance().MarkComplete();
    }

    // Write a batch journal only on completion or failure
    WriteProgressJournal(output_dir, ProgressTracker::Instance().GetProgress());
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
    esfa::Processor processor(registry);
    std::any ctx = GcContext{ const_cast<esfa::interface::Registry*>(&registry) };

    esfa::interface::AssetMeta meta;
    meta.name = format;
    meta.size = static_cast<uint32_t>(size);

    std::vector<uint8_t> src(
        static_cast<uint8_t*>(data),
        static_cast<uint8_t*>(data) + size);
    auto inStream = std::make_shared<esfa::stream::MemoryStream>(std::move(src));

    auto asset = processor.ParseAsset(format, inStream, meta, ctx, esfa::bit::Endianness::Big);

    auto outStream = std::make_shared<esfa::stream::MemoryStream>();
    processor.ExportAsset(format, std::move(asset), outStream, ctx,
                           esfa::bit::Endianness::Native, size);

    std::vector<uint8_t> result = outStream->GetBuffer();
    if (result.size() != size)
        throw std::runtime_error(
            "InMemorySwap: output size does not match input size (in " +
            std::to_string(size) + ", out " + std::to_string(result.size()) + ")");

    std::memcpy(data, result.data(), result.size());
}

std::vector<uint8_t> InMemorySwapAlloc(
    const esfa::interface::Registry& registry,
    const std::string& format,
    const void* data,
    std::size_t size)
{
    esfa::Processor processor(registry);
    std::any ctx = GcContext{ const_cast<esfa::interface::Registry*>(&registry) };

    esfa::interface::AssetMeta meta;
    meta.name = format;
    meta.size = static_cast<uint32_t>(size);

    std::vector<uint8_t> src(
        static_cast<const uint8_t*>(data),
        static_cast<const uint8_t*>(data) + size);
    auto inStream = std::make_shared<esfa::stream::MemoryStream>(std::move(src));

    auto asset = processor.ParseAsset(format, inStream, meta, ctx, esfa::bit::Endianness::Big);

    auto outStream = std::make_shared<esfa::stream::MemoryStream>();
    processor.ExportAsset(format, std::move(asset), outStream, ctx, esfa::bit::Endianness::Native,
                          std::numeric_limits<uint64_t>::max());

    return outStream->GetBuffer();
}
  
}
