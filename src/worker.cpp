#include "worker.hpp"

#include <any>
#include <fstream>
#include <limits>
#include <memory>
#include <memory_resource>
#include <string>

#include "esfa/processing/stream/memory_stream.hpp"

#include "gcesfa/compression/gzip.hpp"
#include "gcesfa/progress.hpp"
#include "gcesfa/logger.hpp"
#include "gcesfa/compression/yaz0.hpp"
#include "gcesfa/context.hpp"
#include "gcesfa/utils/error_utils.hpp"
#include "gcesfa/utils/mmap.hpp"

namespace gcesfa::detail {

namespace {

using esfa::interface::AssetMeta;
using esfa::interface::Registry;

std::vector<uint8_t> ReadAssetBytes(const AssetMeta& meta)
{
    std::error_code ec;
    if (meta.size > 0 && std::filesystem::is_regular_file(meta.sourceFile, ec))
    {
        try
        {
            utils::MemoryMapping mapping(meta.sourceFile, meta.offset, meta.size);
            if (mapping.IsValid())
            {
                auto span = mapping.GetSpan();
                return std::vector<uint8_t>(span.data(), span.data() + span.size());
            }
        }
        catch (...) {} // fall through to plain file read
    }

    std::ifstream file(meta.sourceFile, std::ios::binary);

    if (!file) {
        throw std::runtime_error("failed to open " + meta.sourceFile.string());
    }

    file.seekg(meta.offset);
    std::vector<uint8_t> bytes(meta.size);
    file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (static_cast<std::size_t>(file.gcount()) != bytes.size())
        throw std::runtime_error("short read from " + meta.sourceFile.string());

    return bytes;
}

bool DecompressIfYaz0(std::vector<uint8_t>& bytes)
{
    if (bytes.size() < 16 || !compression::IsYaz0(bytes.data(), 16))
        return false;

    bytes = compression::DecompressYaz0(bytes.data(), bytes.size());
    return true;
}

bool DecompressIfGzip(std::vector<uint8_t>& bytes)
{
    if (bytes.size() < 2 || !compression::IsGzip(bytes.data(), bytes.size()))
        return false;

    bytes = compression::DecompressGzip(bytes.data(), bytes.size());
    return true;
}

std::shared_ptr<esfa::interface::ParsedAsset> LoadAndParse(
    esfa::Processor& processor,
    const AssetMeta& meta,
    std::any& ctx)
{
    std::vector<uint8_t> bytes = ReadAssetBytes(meta);

    AssetMeta parseMeta = meta;
    if (DecompressForParse(meta.name, bytes))
    {
        parseMeta.offset = 0;
        parseMeta.size = static_cast<uint32_t>(bytes.size());
    }

    auto stream = std::make_shared<esfa::stream::MemoryStream>(std::move(bytes));
    return processor.ParseAsset(meta.name, stream, parseMeta, ctx, esfa::bit::Endianness::Big);
}

void SwapOne(
    esfa::Processor& processor,
    const Registry& registry,
    std::pmr::memory_resource* memResource,
    const AssetMeta& meta,
    const std::filesystem::path& destFile)
{
    std::any ctx = GcContext{ const_cast<Registry*>(&registry), memResource };

    auto asset = LoadAndParse(processor, meta, ctx);

    processor.ExportAsset(
        meta.name,
        std::move(asset),
        destFile,
        ctx,
        esfa::bit::Endianness::Native,
        meta.maxOutputSize.value_or(std::numeric_limits<uint64_t>::max()));
}

std::string PeekFourCC(const AssetMeta& meta)
{
    try
    {
        std::ifstream f(meta.sourceFile, std::ios::binary);
        if (f)
        {
            f.seekg(meta.offset);
            uint8_t hdr[4] = {0};
            f.read(reinterpret_cast<char*>(hdr), 4);
            const auto n = f.gcount();
            if (n > 0)
                return utils::FormatFourCCFromBytes(hdr, static_cast<size_t>(n));
        }
    }
    catch (...) {}
    return "<unknown>";
}

void LogSwapFailure(const AssetMeta& meta, std::size_t index, std::size_t total, const char* what)
{
    gcesfa::log(
        gcesfa::LogLevel::Error,
        "[GCESFA] [%zu/%zu] failed swapping (format: '%s', path: '%s', offset: 0x%X (%u), FourCC: %s): %s",
        index + 1, total,
        meta.name.c_str(),
        meta.sourceFile.string().c_str(),
        meta.offset, meta.offset,
        PeekFourCC(meta).c_str(),
        what);
}

} // namespace

bool DecompressForParse(std::string_view format, std::vector<uint8_t>& bytes)
{
    // Archive parsers handle Yaz0 themselves so non-archive .szs files keep original bytes.
    const bool archiveHandlesYaz0 =
        format == "arc" || format == "rarc" || format == "szs";
    return (!archiveHandlesYaz0 && DecompressIfYaz0(bytes)) || DecompressIfGzip(bytes);
}

void RunWorker(
    const Registry& registry,
    const std::vector<AssetMeta>& catalog,
    const std::filesystem::path& in_dir,
    const std::filesystem::path& output_dir,
    std::atomic<std::size_t>& nextIndex,
    std::atomic<bool>& hasFailures)
{
    esfa::Processor processor(registry);

    constexpr std::size_t kScratchBufferSize = 4 * 1024 * 1024;
    std::vector<std::byte> scratchBuffer(kScratchBufferSize);

    while (true)
    {
        const std::size_t i = nextIndex.fetch_add(1);
        if (i >= catalog.size()) {
            break;
        }

        // Fresh bump allocator per asset
        std::pmr::monotonic_buffer_resource memResource(
            scratchBuffer.data(), scratchBuffer.size(),
            std::pmr::null_memory_resource());

        const auto& meta = catalog[i];
        const auto relSource = std::filesystem::relative(meta.sourceFile, in_dir);
        const auto destFile = output_dir / relSource;

        try
        {
            gcesfa::log(gcesfa::LogLevel::Debug,
                "[GCESFA] [%zu/%zu] swapping '%s' -> '%s' (size %u)",
                i + 1, catalog.size(),
                meta.sourceFile.string().c_str(),
                destFile.string().c_str(),
                meta.size);

            SwapOne(processor, registry, &memResource, meta, destFile);

            gcesfa::log(gcesfa::LogLevel::Debug,
                "[GCESFA] [%zu/%zu] successfully swapped '%s'",
                i + 1, catalog.size(),
                meta.sourceFile.string().c_str());
        }
        catch (const std::exception& e)
        {
            LogSwapFailure(meta, i, catalog.size(), e.what());
            ProgressTracker::Instance().UpdateFailure(relSource);
            hasFailures.store(true, std::memory_order_relaxed);
            continue;
        }
        catch (...)
        {
            LogSwapFailure(meta, i, catalog.size(), "unknown error");
            ProgressTracker::Instance().UpdateFailure(relSource);
            hasFailures.store(true, std::memory_order_relaxed);
            continue;
        }

        ProgressTracker::Instance().UpdateSuccess(relSource);
    }
}

} // namespace gcesfa::detail
