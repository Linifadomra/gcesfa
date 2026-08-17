#pragma once

/**
 * @file pdt.hpp
 *
 * Data model for the .pdt (MSM streamed-audio side file) format.
 * Used in Mario Party 4, 5, 6, and 7.
 *
 * References
 *  - Mario Party 4 (msm_data.h)
 *  - https://github.com/AxioDL/musyx
 */

#include <any>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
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

// MSM_STREAM (8 bytes)
struct PdtStream
{
    int32_t sampleOffset  = 0; // sampleOfs: byte offset into this group's stream sample data
    int16_t adpcmParamIdx = 0; // index into PdtContainer::adpcmParams
    uint16_t pad          = 0; // unused typed field, endian-normalized
};

// MSM_STREAM_PACK. 0x20 bytes (6 + 2 + 4 + 4 + 2*8 = 32).
struct PdtStreamPack
{
    int8_t flag = 0; // bit0 = stereo, bit1 = loop (MSM_STREAM_FLAG_STEREO/LOOP)
    int8_t vol  = 0;
    int8_t pan  = 0;
    int8_t span = 0;
    int8_t auxA = 0;
    int8_t auxB = 0;
    uint16_t frq = 0;
    uint32_t loopOfsEnd   = 0;
    uint32_t loopOfsStart = 0;
    std::array<PdtStream, 2> stream{};
};

// SND_ADPCMSTREAM_INFO (musyx.h). 0x20 bytes
struct PdtAdpcmInfo
{
    std::array<int16_t, 16> coefTab{};
};

struct PdtContainer : public esfa::interface::ParsedAsset
{
    static constexpr std::size_t kHeaderSize          = 0x20;
    static constexpr std::size_t kStreamPackEntrySize = 0x20;
    static constexpr std::size_t kAdpcmInfoEntrySize  = 0x20;

    PdtHeader header;

    // Absolute file offsets for each stream ID. Zero marks an unused ID.
    std::vector<uint32_t> streamPackList;

    // [adpcmParamOfs, streamPackOfs): array of PdtAdpcmInfo (SND_ADPCMSTREAM_INFO).
    // Indexed by PdtStream::adpcmParamIdx.
    std::vector<PdtAdpcmInfo> adpcmParams;

    // [streamPackOfs, sampleOfs): array of PdtStreamPack.
    std::vector<PdtStreamPack> streamPacks;

    // [sampleOfs, EOF): raw ADPCM sample audio. Never byte-swapped.
    std::vector<uint8_t> sampleData;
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
