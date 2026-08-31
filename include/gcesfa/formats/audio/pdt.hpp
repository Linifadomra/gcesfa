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

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// MSM_STREAM_HEADER (0x20 bytes).
struct PdtHeader
{
    int16_t  version            = 0; ///< Format version (typically 1)
    int16_t  streamMax          = 0; ///< Maximum number of streams (0 indicates no stream data)
    int32_t  chanMax            = 0; ///< Maximum channels (typically 2 for stereo)
    int32_t  sampleFrq          = 0; ///< Sample frequency in Hz (typically 32000)
    int32_t  maxBufs            = 0; ///< Maximum buffers
    uint32_t streamPackListOfs  = 0; ///< Absolute file offset to stream pack list
    uint32_t adpcmParamOfs      = 0; ///< Absolute file offset to ADPCM parameters
    uint32_t streamPackOfs      = 0; ///< Absolute file offset to stream packs
    uint32_t sampleOfs          = 0; ///< Absolute file offset to raw sample data
};

// MSM_STREAM (0x08 bytes).
struct PdtStream
{
    int32_t  sampleOffset  = 0; ///< Byte offset into sample data section
    int16_t  adpcmParamIdx = 0; ///< Index into ADPCM parameters array
    uint16_t pad          = 0;  ///< Alignment padding
};

// MSM_STREAM_PACK (0x20 bytes).
struct PdtStreamPack
{
    int8_t   flag         = 0;  ///< Bit flags (bit0 for stereo, bit1 for loop)
    int8_t   vol          = 0;  ///< Volume level (0 to 127)
    int8_t   pan          = 0;  ///< Panning position (0 left, 64 center, 127 right)
    int8_t   span         = 0;  ///< Surround panning position
    int8_t   auxA         = 0;  ///< Auxiliary channel send A level
    int8_t   auxB         = 0;  ///< Auxiliary channel send B level
    uint16_t frq          = 0;  ///< Playback sample frequency in Hz
    uint32_t loopOfsEnd   = 0;  ///< Loop end position in samples
    uint32_t loopOfsStart = 0;  ///< Loop start position in samples
    std::array<PdtStream, 2> stream{}; ///< Left and right stream parameters (0x10 bytes)
};

// SND_ADPCMSTREAM_INFO (0x20 bytes).
struct PdtAdpcmInfo
{
    std::array<int16_t, 16> coefTab{}; ///< Sixteen ADPCM prediction coefficients for decoding GameCube DSP ADPCM audio
};

struct PdtContainer : public esfa::interface::ParsedAsset
{
    static constexpr size_t kHeaderSize          = 0x20;
    static constexpr size_t kStreamPackEntrySize = 0x20;
    static constexpr size_t kAdpcmInfoEntrySize  = 0x20;

    PdtHeader header;                      ///< Streamed audio header (0x20 bytes)
    std::vector<uint32_t> streamPackList;  ///< Array of stream pack offset pointers
    std::vector<PdtAdpcmInfo> adpcmParams; ///< ADPCM stream coefficient tables
    std::vector<PdtStreamPack> streamPacks;///< Stream pack parameter structures
    std::vector<uint8_t> sampleData;       ///< Raw ADPCM audio sample stream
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
