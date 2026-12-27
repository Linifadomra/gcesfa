#pragma once

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

#include <cstdint>


namespace gcesfa::formats {

struct TmpkFileEntry {
    std::string name;
    std::vector<uint8_t> data;

    uint32_t name_offset;
    uint32_t file_offset;
    uint32_t file_size;
    uint32_t padding;
};

// Top-Level Asset Representation for .pack archive files.
class TmpkArchive : public esfa::interface::ParsedAsset {
public:
    uint32_t magic;
    uint32_t file_count;
    uint64_t padding;
    std::vector<TmpkFileEntry> files;
};

std::shared_ptr<TmpkArchive> ParseTmpkToc(esfa::binary::Reader& reader);

void RegisterTmpk(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
