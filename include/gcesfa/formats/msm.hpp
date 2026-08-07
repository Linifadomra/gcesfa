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
 * Chunk 0 is MSM_INFO and chunk 1 is an MSM_AUXPARAM array (see
 * include/game/msm_data.h); both are field-typed below.
 * Chunks 4, 7, and 8 are not currently reverse-engineered and are
 * therefore preserved as raw, byte-exact blobs.
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// Chunk 2: group / sound-bank directory. 0x20 bytes per entry.
// Mirrors MSM_GRP_INFO in include/game/msm_data.h. Every entry has real
// dataOfs/dataSize/sampOfs/sampSize regardless of stackNo -- stackNo is a
// group-stack index (0 is a valid stack, not "no data") and must not be
// used to decide whether to read/write this entry's chunk-5/6 payload.
struct MsmGroupDirEntry
{
    uint16_t groupId        = 0;
    uint8_t  stackNo        = 0;       // MSM_GRP_INFO::stackNo, group-stack index (A/B)
    uint8_t  subGrpId       = 0;       // MSM_GRP_INFO::subGrpId
    uint32_t bankOffset     = 0;       // relative to chunk 5 start
    uint32_t bankSize       = 0;       // total size of this group's data in chunk 5
    uint32_t sampDataOffset = 0;       // relative to chunk 6 start
    uint32_t sampDataSize   = 0;
    std::array<uint8_t, 12> padding{}; // preserved verbatim, not swapped (not reverse engineered)
};

// Chunk 3: sequence (SNG) group directory. 0x10 bytes per entry.
// The trailing 4 bytes are not reverse engineered (wiki: "??? / padding?")
struct MsmSequenceDirEntry
{
    uint16_t sequenceGroupId = 0;
    uint16_t reserved0       = 0;
    uint32_t sngOffset       = 0;         // relative to the owning group's .SNG base offset
    uint32_t sngSize         = 0;
    std::array<uint8_t, 4> unknownTail{}; // preserved verbatim, not swapped (not reverse engineered)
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

// .sdir sample entry. 0x20 bytes.
struct MsmSdirEntry
{
    uint16_t sampleId          = 0;
    uint16_t reserved0         = 0;
    uint32_t sampleOffset      = 0; // relative to this group's sample data (chunk 6)
    uint32_t unknown0          = 0; // always 0 in every sample checked
    uint8_t  pitch             = 0; // MIDI root key; 0 => treat as 60 (middle C) at runtime
    uint8_t  reserved1         = 0;
    uint16_t sampleRate        = 0;
    uint32_t numSamplesAndFmt  = 0; // low 24 bits = sample count, top 8 bits = sample format
    uint32_t loopStartSample   = 0;
    uint32_t loopLengthSamples = 0;
    uint32_t adpcmParmOffset   = 0; // relative to the .sdir region's own start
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

    // MsmGroupDirEntry::bankSize (the group's total chunk-5 footprint):
    //   poolSize = projOffset - poolOffset
    //   projSize = sdirOffset - projOffset
    //   sdirSize = sngBaseOffset - sdirOffset (informational only; actual
    //              .sdir parsing stops at the 0xFFFFFFFF sentinel)
    //   sngSize  = bankSize - sngBaseOffset
    //
    // poolData (POOL_DATA + MEM_DATA chain) and projData (GROUP_DATA chain)
    // are musyx runtime structures (external/musyx/include/musyx/synthdata.h)
    // that the game walks via raw pointer arithmetic (nextOff-linked lists,
    // sentinel-terminated u16 ID arrays). Their chain-traversal fields
    // (POOL_DATA's 4 offsets, GROUP_DATA's nextOff/id/type/*Off fields,
    // MEM_DATA's nextOff/id) are byte-swapped in place by SwapPoolData /
    // SwapProjData in msm.cpp so sndPushGroup can walk them; the deeper
    // per-node payloads (MEM_DATA's layer/keymap/macro table contents,
    // FX_DATA) are not yet reverse engineered and are left as raw bytes.
    std::vector<uint8_t> poolData;
    std::vector<uint8_t> projData;
    std::vector<uint8_t> sngData;

    std::vector<uint8_t> sampData;
};

// Chunk 0: MSM_INFO (sndInit params). 0x40 bytes.
// Mirrors MSM_INFO in include/game/msm_data.h. Field-typed (not a raw blob)
// because musMax/seMax/minMem/aramSize/grpBufSizeA/grpBufSizeB/dummyMusSize/unk24
// are multi-byte and must be endian-swapped individually.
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

// Chunk 1: MSM_AUXPARAM array. 0x28 bytes per entry (type + pad[3] + a
// 0x24-byte union, sized to the largest variant, Delay).
// Mirrors MSM_AUXPARAM_REVERBHI/REVERBSTD/CHORUS/DELAY in
// include/game/msm_data.h. Only the union member matching `type` is
// parsed as typed fields; the remaining tail bytes of the 0x24-byte
// union (unused by that variant) are preserved verbatim.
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
    float coloration = 0, mix = 0, time = 0, damping = 0, preDelay = 0;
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
    static constexpr size_t kUnionSize = 0x24;

    int8_t type = 0;
    std::array<uint8_t, 3> pad{};

    // Only the member matching `type` is meaningful.
    MsmAuxParamReverbHi revHi{};
    MsmAuxParamReverbStd revStd{};
    MsmAuxParamChorus chorus{};
    MsmAuxParamDelay delay{};

    // Bytes of the 0x24-byte union past whichever variant's typed size,
    // preserved verbatim (unswapped, since their lane width is unknown
    // for an inactive/unrecognized variant).
    std::vector<uint8_t> unionTail;
};

struct MsmContainer : public esfa::interface::ParsedAsset
{
    static constexpr size_t kChunkCount = 9;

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

    // Chunk 3: sequence group directory (typed)
    std::vector<MsmSequenceDirEntry> sequenceDirectory;

    // Chunk 4: never reverse engineered. no public tool references it
    std::vector<uint8_t> chunk4Raw;

    // Chunks 5 + 6 combined
    std::vector<MsmGroup> groups;

    // Chunk 7: never reverse engineered. no public tool references it
    std::vector<uint8_t> chunk7Raw;

    // Chunk 8: Wiki describes a self-describing count+stride table, but no working parser has ever verified it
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
