#include "gcesfa/formats/archives/tmpk.hpp"
#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"

namespace {

std::shared_ptr<esfa::interface::ParsedAsset> 
    ParseTmpk(
        esfa::binary::Reader&, 
        const esfa::interface::AssetMeta&, 
        esfa::interface::AssetContext&
) {
    auto archive = std::make_shared<gcesfa::formats::TmpkArchive>();



    return archive;
}

void WriteTmpk(
        esfa::binary::Writer&, 
        std::shared_ptr<esfa::interface::ParsedAsset>, 
        esfa::interface::AssetContext&
    ) {
}

}

void gcesfa::formats::SwapTmpkInPlace([[maybe_unused]] uint8_t* data, [[maybe_unused]] size_t size, [[maybe_unused]] bool dataIsBigEndian) {
    throw std::runtime_error("SwapTmpkInPlace: Unimplemented");
}

void gcesfa::formats::RegisterTmpk(esfa::interface::Registry& registry) {
    registry.RegisterReader("pack", ParseTmpk);
    registry.RegisterWriter("pack", WriteTmpk);
}