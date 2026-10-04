#include <algorithm>
#include <fstream>
#include <limits>

#include "esfa/esfa.hpp"
#include "esfa/processing/stream/file_stream.hpp"
#include "esfa/processing/stream/bounded_stream.hpp"
#include "esfa/processing/stream/memory_stream.hpp"

#include "gcesfa/gcesfa.hpp"
#include "gcesfa/search/search.hpp"
#include "gcesfa/progress.hpp"
#include "gcesfa/logger.hpp"
#include "gcesfa/compression/yaz0.hpp"

#include "gcesfa/formats/formats.hpp"
#include "gcesfa/context.hpp"
#include "gcesfa/utils/error_utils.hpp"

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
    const std::filesystem::path& out_dir)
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
            detail::WriteProgress(output_dir, progress);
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
    detail::WriteProgress(output_dir, cursor);

    esfa::Processor processor(registry);

    for (std::size_t i = startIndex; i < catalog.size(); ++i)
    {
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

            std::any ctx = GcContext{ const_cast<esfa::interface::Registry*>(&registry) };

            std::shared_ptr<esfa::interface::ParsedAsset> asset;

            auto fileStream = std::make_shared<esfa::stream::FileStream>(
                meta.sourceFile, esfa::stream::FileMode::Read);
            auto bounded = std::make_shared<esfa::stream::BoundedStream>(
                fileStream, meta.offset, meta.size);

            if (meta.size >= 16)
            {
                uint8_t header[16];
                bounded->Read(reinterpret_cast<char*>(header), sizeof(header));
                bounded->Seek(0, esfa::stream::SeekOffsetType::Start);

                if (compression::IsYaz0(header, sizeof(header)))
                {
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
                }
                else
                {
                    asset = processor.ParseAsset(
                        format,
                        bounded,
                        meta,
                        ctx,
                        esfa::bit::Endianness::Big);
                }
            }
            else
            {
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

            cursor.status = SwapStatus::Incomplete;
            cursor.failedOn = relSource;

            detail::WriteProgress(output_dir, cursor);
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

            cursor.status = SwapStatus::Incomplete;
            cursor.failedOn = relSource;

            detail::WriteProgress(output_dir, cursor);
            continue;
        }

        cursor.lastSuccess = relSource;
        cursor.failedOn.clear();

        detail::WriteProgress(output_dir, cursor);
    }

    cursor.status = SwapStatus::Complete;
    cursor.failedOn.clear();

    detail::WriteProgress(output_dir, cursor);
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
