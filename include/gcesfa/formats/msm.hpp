#pragma once

/**
 * @file msm.hpp
 *
 * Data model for the .msm (Mario Party 4-7 / DDR Mario Mix / GSND) audio
 * container format.
 *
 * References:
 *  - https://github.com/Yoshimaster96/mpgc-sound-tools/wiki/MSM-File-Format
 *  - https://github.com/Yoshimaster96/mpgc-sound-tools (dump_msm.c, dump_msm_sng.c, bank2sf2.cpp)
 *  - msm.py (DDR Mario Mix extractor)
 *  - https://github.com/AxioDL/amuse (AudioGroupSampleDirectory.hpp)
 *
 * Chunk 0 is MSM_INFO; chunk 1 is an MSM_AUXPARAM array.
 * Chunk 4 is the MSM_SE[] table.
 * Chunk 7 contains dummy-song ARR data. Chunk 8 is unknown and preserved as a raw blob.
 */

#include <any>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// Chunk 2: group/sound-bank directory; 0x20 bytes per MSM_GRP_INFO entry.
// Read/write dataOfs/dataSize/sampOfs/sampSize regardless of stackNo; 0 is valid.
struct MsmGroupDirEntry
{
    uint16_t groupId        = 0;
    int8_t   stackNo        = 0;       // MSM_GRP_INFO::stackNo, group-stack index (A/B)
    int8_t   subGrpId       = 0;       // MSM_GRP_INFO::subGrpId
    uint32_t bankOffset     = 0;       // relative to chunk 5 start
    uint32_t bankSize       = 0;       // total size of this group's data in chunk 5
    uint32_t sampDataOffset = 0;       // relative to chunk 6 start
    uint32_t sampDataSize   = 0;
    std::array<uint8_t, 12> padding{}; // preserved verbatim, not swapped (not reverse engineered)
};

// Chunk 3: MSM_MUS sequence directory. 0x10 bytes per entry.
struct MsmSequenceDirEntry
{
    uint16_t soundGroupId    = 0;
    uint16_t songId          = 0;
    uint32_t songOffset      = 0; // relative to the selected group SNG or chunk 7
    uint32_t songSize        = 0;
    int8_t songGroup         = 0; // group-directory index, or negative for chunk 7
    int8_t volume            = 0;
    std::array<uint8_t, 2> padding{};
};

// Per-group sub-header living at the start of a group's data in chunk 5.
// All four offsets are relative to this header's own start.
struct MsmGroupHeader
{
    uint32_t poolOffset    = 0;
    uint32_t projOffset    = 0;
    uint32_t sdirOffset    = 0;
    uint32_t sngBaseOffset = 0;
};

// .sdir sample entry. 0x20 bytes. Matches MusyX SDIR_DATA_INTER:
// id, ref, sampleOffset, addr, SAMPLE_HEADER(info/length/loop/loopLen), extraData.
struct MsmSdirEntry
{
    uint16_t sampleId       = 0;
    uint16_t referenceCount = 0;
    uint32_t sampleOffset   = 0; // relative to this group's sample data (chunk 6)
    uint32_t runtimeAddress = 0; // runtime pointer slot; normally 0 on disk
    uint32_t info         = 0; // SAMPLE_HEADER.info (pitch in high byte, rate in low 16)
    uint32_t numSamplesAndFmt = 0; // low 24 bits = sample count, top 8 = format
    uint32_t loopStartSample  = 0;
    uint32_t loopLengthSamples = 0;
    uint32_t adpcmParmOffset  = 0; // relative to the .sdir region's own start
};

struct MsmAdpcmCoefs
{
    uint16_t bytesPerFrame = 8;    // observed as always 8 (one ADPCM frame)
    uint8_t  ps            = 0;
    uint8_t  loopPs        = 0;
    int16_t  hist2         = 0;
    int16_t  hist1         = 0;
    std::array<int16_t, 16> coefs{}; // 8 (coef, coef) pairs
};

struct MsmSdirSample
{
    MsmSdirEntry  entry;
    MsmAdpcmCoefs coefs;
};

struct MsmGroup
{
    MsmGroupHeader header;

    std::vector<MsmSdirSample> sdirSamples;
    uint16_t sdirSentinelReferenceCount = 0xFFFF;

    // MsmGroupDirEntry::bankSize (the group's total chunk-5 footprint):
    //   poolSize = projOffset - poolOffset
    //   projSize = sdirOffset - projOffset
    //   sdirSize = sngBaseOffset - sdirOffset (informational only)
    //   sngSize  = bankSize - sngBaseOffset
    //
    // poolData/projData are MusyX linked-list structures; traversal fields and
    // MSTEP/LAYER/KEYMAP payloads are byte-swapped. Curve payloads stay BE
    // (MusyX swaps them at use time in mcmdSetADSR).
    std::vector<uint8_t> poolData;
    std::vector<uint8_t> projData;
    std::vector<uint8_t> sngData;

    std::vector<uint8_t> sampData;
};

// Chunk 0: MSM_INFO (sndInit params), 0x40 bytes; field-typed for endian swapping.
struct MsmInfo
{
    int8_t voices = 0, music = 0, sfx = 0, grpMax = 0;
    uint16_t musMax = 0, seMax = 0;
    int8_t musChanMax = 0, stackDepthA = 0, stackDepthB = 0, surroundF = 0;
    std::array<uint8_t, 2> unkC{};
    int8_t auxParamA = 0, auxParamB = 0;
    int32_t minMem = 0, aramSize = 0, grpBufSizeA = 0, grpBufSizeB = 0;
    int32_t dummyMusSize = 0, unk24 = 0;
    int8_t baseGrpNum = 0;
    std::array<int8_t, 23> baseGrp{};
};

// Chunk 1: MSM_AUXPARAM array, 0x28 bytes/entry. Parse the union variant
// selected by type; preserve its unused tail bytes verbatim.
enum class MsmAuxParamType : int8_t
{
    ReverbHi = 0,
    ReverbStd = 1,
    Chorus = 2,
    Delay = 3,
};

struct MsmAuxParamReverbHi
{
    uint32_t tempDisableFX = 0;
    float coloration = 0, mix = 0, time = 0, damping = 0, preDelay = 0, crosstalk = 0;
};

struct MsmAuxParamReverbStd
{
    uint32_t tempDisableFX = 0;
    float coloration = 0, mix = 0, time = 0, damping = 0, preDelay = 0, crosstalk = 0;
};

struct MsmAuxParamChorus
{
    uint32_t baseDelay = 0, variation = 0, period = 0;
};

struct MsmAuxParamDelay
{
    std::array<uint32_t, 3> delay{}, feedback{}, output{};
};

struct MsmAuxParam
{
    static constexpr std::size_t kUnionSize = 0x24;

    int8_t type = 0;
    std::array<uint8_t, 3> pad{};

    // Only the member matching `type` is meaningful.
    MsmAuxParamReverbHi revHi{};
    MsmAuxParamReverbStd revStd{};
    MsmAuxParamChorus chorus{};
    MsmAuxParamDelay delay{};

    // Bytes of the 0x24-byte union past whichever variant's typed size,
    // (unswapped, since their lane width is unknown for an inactive/unrecognized variant).
    std::vector<uint8_t> unionTail;
};

struct MsmContainer : public esfa::interface::ParsedAsset
{
    static constexpr std::size_t kChunkCount = 9;

    // Header (0x60 bytes total)
    uint32_t version   = 0; // observed as 2 in every file checked
    uint32_t reserved0 = 0; // always 0

    std::array<uint32_t, kChunkCount> chunkOffsets{};
    std::array<uint32_t, kChunkCount> chunkSizes{};

    std::array<uint8_t, 8> headerPadding{}; // preserved verbatim

    // Chunk 0: MSM_INFO (sndInit params)
    MsmInfo info;

    // Chunk 1: MSM_AUXPARAM array
    std::vector<MsmAuxParam> auxParams;

    // Chunk 2: group directory (typed)
    std::vector<MsmGroupDirEntry> groupDirectory;

    // Chunk 3: MSM_MUS sequence directory (typed)
    std::vector<MsmSequenceDirEntry> sequenceDirectory;

    // Chunk 4: raw MSM_SE entries, converted in place.
    std::vector<uint8_t> chunk4Raw;

    // Chunks 5 + 6 backing bytes preserve gaps outside the typed group ranges.
    std::vector<uint8_t> chunk5Backing;
    std::vector<uint8_t> chunk6Backing;

    // Typed group data overlaid on chunks 5 + 6 during export.
    std::vector<MsmGroup> groups;

    // Chunk 7: dummy music ARR data, converted in place.
    std::vector<uint8_t> chunk7Raw;

    // Chunk 8 is unmodeled and preserved as raw bytes.
    std::vector<uint8_t> chunk8Raw;
};

std::shared_ptr<esfa::interface::ParsedAsset> ParseMsm(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& ctx);

void ExportMsm(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& ctx);

void RegisterMsm(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
