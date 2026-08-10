#include <algorithm>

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
    // TODO: split responsibilities
    ProgressInformation progress = IsSwapped(dir);

    if (progress.status == SwapStatus::Complete)
    {
        return; // nothing to do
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
                    std::filesystem::relative(meta.sourceFile, dir, ec);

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
                            std::filesystem::relative(meta.sourceFile, dir, ec);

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
                    // TODO: Starting from index 0 will reprocess assets that were already swapped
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
                // TODO: Starting from index 0 will reprocess assets that were already swapped
                gcesfa::log(
                    gcesfa::LogLevel::Warning,
                    "[GCESFA] failed asset '%s' is no longer present\n"
                    "      in the asset catalog; starting from the beginning",
                    progress.failedOn.string().c_str());
            }

            progress.failedOn.clear();
            detail::WriteProgress(dir, progress);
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
                    std::filesystem::relative(meta.sourceFile, dir, ec);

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
    detail::WriteProgress(dir, cursor);

    for (std::size_t i = startIndex; i < catalog.size(); ++i)
    {
        const auto& meta = catalog[i];
        const auto& format = meta.name;
        const auto relSource =
            std::filesystem::relative(meta.sourceFile, dir);

        try
        {
            gcesfa::log(
                gcesfa::LogLevel::Debug,
                "[GCESFA] swapping '%s'",
                meta.sourceFile.string().c_str());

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
            auto asset = registry.Parse(format, reader, meta, ctx);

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

            registry.Export(format, writer, asset, ctx);
            writer.Close();

            std::filesystem::rename(tempFile, meta.sourceFile);
        }
        catch (...)
        {
            cursor.status = SwapStatus::Incomplete;
            cursor.failedOn = relSource;

            detail::WriteProgress(dir, cursor);

            throw; // propagate
        }

        cursor.lastSuccess = relSource;
        cursor.failedOn.clear();

        detail::WriteProgress(dir, cursor);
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
