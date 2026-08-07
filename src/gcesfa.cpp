#include "gcesfa/gcesfa.hpp"
#include "gcesfa/formats/bti.hpp"
#include "gcesfa/formats/msm.hpp"
#include "gcesfa/formats/pdt.hpp"
#include "gcesfa/search/search.hpp"

#include "esfa/processing/stream/file_stream.hpp"
#include "esfa/processing/stream/bounded_stream.hpp"

namespace gcesfa {

std::vector<esfa::interface::AssetMeta> BuildAssetCatalog(
    esfa::interface::Registry& registry,
    const std::filesystem::path& dir,
    const gcesfa::search::SearchConfig config)
{
    std::vector<esfa::interface::AssetMeta> catalog;
    
    gcesfa::search::search(config, registry, dir, catalog);

    return catalog;
}

void SwapAssets(
    const esfa::interface::Registry& registry,
    const std::vector<esfa::interface::AssetMeta>& catalog)
{
    for (const auto& meta : catalog)
    {
        const auto& format = meta.name;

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

        auto asset =
            registry.Parse(format, reader, meta, ctx);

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

        std::filesystem::rename(
            tempFile,
            meta.sourceFile);
    }
}

void RegisterDefaultFormats(esfa::interface::Registry& registry)
{
    formats::RegisterBti(registry);
    formats::RegisterMsm(registry);
    formats::RegisterPdt(registry);
}

}
