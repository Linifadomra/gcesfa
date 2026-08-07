#pragma once

/**
 * @file pdt.hpp
 *
 * Data model for the .pdt (MSM streamed-audio side file) format.
 * Referenced by MSM_STREAM_HEADER / MSM_STREAM_PACK in
 * include/game/msm_data.h. Only the 0x20-byte header is currently
 * reverse-engineered; the streamPackList/adpcmParam/streamPack regions
 * that follow are variable-layout and pointer-chased at runtime
 * (see msmStreamInit in src/msm/msmstream.c), so they are preserved
 * as raw, byte-exact blobs for now.
 */

#include <cstdint>
#include <vector>

#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// MSM_STREAM_HEADER. 0x20 bytes.
struct PdtHeader
{
    int16_t version = 0;
    int16_t streamMax = 0;
    int32_t chanMax = 0;
    int32_t sampleFrq = 0;
    int32_t maxBufs = 0;
    uint32_t streamPackListOfs = 0;
    uint32_t adpcmParamOfs = 0;
    uint32_t streamPackOfs = 0;
    uint32_t sampleOfs = 0;
};

struct PdtContainer : public esfa::interface::ParsedAsset
{
    PdtHeader header;

    // Everything from the end of the header to EOF: streamPackList,
    // adpcmParam, streamPack, and sample data regions. Not reverse
    // engineered as typed fields yet; preserved verbatim.
    std::vector<uint8_t> bodyRaw;
};

std::shared_ptr<esfa::interface::ParsedAsset> ParsePdt(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& ctx);

void ExportPdt(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& ctx);

void RegisterPdt(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
