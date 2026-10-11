#pragma once

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

#include "esfa/interface/registry.hpp"
#include <cstdint>


namespace gcesfa::formats {

struct TmpkFileEntry {
    std::string name;
    std::vector<uint8_t> data;
};

// Top-Level Asset Representation for .pack archive files.
class TmpkArchive : public esfa::interface::ParsedAsset {
public:
    uint32_t magic = 'TMPK';
    std::vector<TmpkFileEntry> files;
};

void SwapTmpkInPlace(uint8_t* data, size_t size, bool dataIsBigEndian = true);

void RegisterTmpk(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
