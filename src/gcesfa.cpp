#include "gcesfa/gcesfa.hpp"
#include "gcesfa/formats/bti.hpp"

namespace gcesfa {

std::vector<esfa::interface::AssetMeta> BuildAssetCatalog(
    const std::filesystem::path& siphonOutputDir)
{
    std::vector<esfa::interface::AssetMeta> catalog;

    // TODO: walk siphonOutputDir's sys/files split, build one
    // AssetMeta per discovered asset (name, offset, size, sourceFile).

    return catalog;
}

void RegisterDefaultFormats(esfa::interface::Registry& registry)
{
    formats::RegisterBti(registry);
}

}
