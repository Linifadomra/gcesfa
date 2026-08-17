// test/test_msm.cpp
//
// Verifies MSM (GSND) endian conversion
// The resulting LE file must:
//  1. Have the same size/layout as the BE file (chunk offsets/sizes are
//     copied through verbatim by ExportMsm, not recomputed).
//  2. Preserve all semantic MsmContainer values.
//  3. Byte-swap endian-sensitive integer fields.
//  4. Preserve opaque blob/padding/reserved bytes untouched.

#include <any>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <vector>

#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/bounded_stream.hpp"
#include "esfa/processing/stream/file_stream.hpp"

#include "gcesfa/formats/msm.hpp"
#include "gcesfa/gcesfa.hpp"

namespace {

using gcesfa::formats::MsmContainer;

constexpr std::size_t kMagicOffset         = 0x00;
constexpr std::size_t kVersionOffset       = 0x04;
constexpr std::size_t kFileSizeOffset      = 0x08; // placeholder; see note in main()
constexpr std::size_t kReserved0Offset     = 0x0C;
constexpr std::size_t kChunkTableOffset    = 0x10; // 9 * (u32 offset, u32 size)
constexpr std::size_t kHeaderPaddingOffset = 0x58;
constexpr std::size_t kHeaderPaddingSize   = 8;
constexpr std::size_t kHeaderSize          = 0x60;

// Chunk file-absolute layout.
constexpr std::uint32_t kChunk0Offset = 0x60, kChunk0Size = 0x40; // MSM_INFO
constexpr std::uint32_t kChunk1Offset = 0xA0, kChunk1Size = 0x28; // 1 MSM_AUXPARAM entry
constexpr std::uint32_t kChunk2Offset = 0xC8, kChunk2Size = 0x20; // 1 group dir entry
constexpr std::uint32_t kChunk3Offset = 0xE8, kChunk3Size = 0x10; // 1 sequence dir entry
constexpr std::uint32_t kChunk4Offset = 0xF8, kChunk4Size = 4;
constexpr std::uint32_t kChunk5Offset = 0xFC, kChunk5Size = 0x64; // 1 group's bank data
constexpr std::uint32_t kChunk6Offset = 0x160, kChunk6Size = 6;   // that group's sample data
constexpr std::uint32_t kChunk7Offset = 0x166, kChunk7Size = 4;
constexpr std::uint32_t kChunk8Offset = 0x16A, kChunk8Size = 4;

constexpr std::size_t kTotalFileSize = kChunk8Offset + kChunk8Size; // 0x16E

// Chunk 1 (MSM_AUXPARAM, 1 entry, type=ReverbHi), file-absolute field offsets.
constexpr std::size_t kAuxTypeOffset           = kChunk1Offset + 0x00;
constexpr std::size_t kAuxPadOffset            = kChunk1Offset + 0x01;
constexpr std::size_t kAuxPadSize              = 3;
constexpr std::size_t kAuxTempDisableFXOffset  = kChunk1Offset + 0x04;
constexpr std::size_t kAuxColorationOffset     = kChunk1Offset + 0x08;
constexpr std::size_t kAuxMixOffset            = kChunk1Offset + 0x0C;
constexpr std::size_t kAuxTimeOffset           = kChunk1Offset + 0x10;
constexpr std::size_t kAuxDampingOffset        = kChunk1Offset + 0x14;
constexpr std::size_t kAuxPreDelayOffset       = kChunk1Offset + 0x18;
constexpr std::size_t kAuxCrosstalkOffset      = kChunk1Offset + 0x1C;
constexpr std::size_t kAuxUnionTailOffset      = kChunk1Offset + 0x20; // ReverbHi uses 0x1C of the 0x24 union
constexpr std::size_t kAuxUnionTailSize        = 8;

// Chunk 0 (MSM_INFO), file-absolute field offsets.
constexpr std::size_t kVoicesOffset      = kChunk0Offset + 0x00;
constexpr std::size_t kMusicOffset       = kChunk0Offset + 0x01;
constexpr std::size_t kSfxOffset         = kChunk0Offset + 0x02;
constexpr std::size_t kGrpMaxOffset      = kChunk0Offset + 0x03;
constexpr std::size_t kMusMaxOffset      = kChunk0Offset + 0x04;
constexpr std::size_t kSeMaxOffset       = kChunk0Offset + 0x06;
constexpr std::size_t kMusChanMaxOffset  = kChunk0Offset + 0x08;
constexpr std::size_t kStackDepthAOffset = kChunk0Offset + 0x09;
constexpr std::size_t kStackDepthBOffset = kChunk0Offset + 0x0A;
constexpr std::size_t kSurroundFOffset   = kChunk0Offset + 0x0B;
constexpr std::size_t kInfoUnkCOffset    = kChunk0Offset + 0x0C;
constexpr std::size_t kInfoUnkCSize      = 2;
constexpr std::size_t kAuxParamAOffset   = kChunk0Offset + 0x0E;
constexpr std::size_t kAuxParamBOffset   = kChunk0Offset + 0x0F;
constexpr std::size_t kMinMemOffset       = kChunk0Offset + 0x10;
constexpr std::size_t kAramSizeOffset     = kChunk0Offset + 0x14;
constexpr std::size_t kGrpBufSizeAOffset  = kChunk0Offset + 0x18;
constexpr std::size_t kGrpBufSizeBOffset  = kChunk0Offset + 0x1C;
constexpr std::size_t kDummyMusSizeOffset = kChunk0Offset + 0x20;
constexpr std::size_t kInfoUnk24Offset    = kChunk0Offset + 0x24;
constexpr std::size_t kBaseGrpNumOffset  = kChunk0Offset + 0x28;
constexpr std::size_t kBaseGrpOffset     = kChunk0Offset + 0x29;
constexpr std::size_t kBaseGrpSize       = 23;

// Chunk 2 (group directory), file-absolute field offsets.
constexpr std::size_t kGroupIdOffset        = kChunk2Offset + 0x00;
constexpr std::size_t kStackNoOffset        = kChunk2Offset + 0x02;
constexpr std::size_t kSubGrpIdOffset       = kChunk2Offset + 0x03;
constexpr std::size_t kBankOffsetOffset     = kChunk2Offset + 0x04;
constexpr std::size_t kBankSizeOffset       = kChunk2Offset + 0x08;
constexpr std::size_t kSampDataOffsetOffset = kChunk2Offset + 0x0C;
constexpr std::size_t kSampDataSizeOffset   = kChunk2Offset + 0x10;
constexpr std::size_t kGroupPaddingOffset   = kChunk2Offset + 0x14;
constexpr std::size_t kGroupPaddingSize     = 12;

// Chunk 3 (sequence directory), file-absolute field offsets.
constexpr std::size_t kSeqGroupIdOffset     = kChunk3Offset + 0x00;
constexpr std::size_t kSeqReserved0Offset   = kChunk3Offset + 0x02;
constexpr std::size_t kSngOffsetOffset      = kChunk3Offset + 0x04;
constexpr std::size_t kSngSizeOffset        = kChunk3Offset + 0x08;
constexpr std::size_t kSeqUnknownTailOffset = kChunk3Offset + 0x0C;
constexpr std::size_t kSeqUnknownTailSize   = 4;

// Chunk 5 (bank / group data), file-absolute field offsets. bankOffset == 0.
constexpr std::size_t kPoolOffsetFieldOffset    = kChunk5Offset + 0x00;
constexpr std::size_t kProjOffsetFieldOffset    = kChunk5Offset + 0x04;
constexpr std::size_t kSdirOffsetFieldOffset    = kChunk5Offset + 0x08;
constexpr std::size_t kSngBaseOffsetFieldOffset = kChunk5Offset + 0x0C;

constexpr std::size_t kPoolDataOffset = kChunk5Offset + 0x10;
constexpr std::size_t kPoolDataSize   = 2;
constexpr std::size_t kProjDataOffset = kChunk5Offset + 0x12;
constexpr std::size_t kProjDataSize   = 2;

// .sdir region: one MsmSdirEntry (0x20) + sentinel (4) + one MsmAdpcmCoefs (0x28).
constexpr std::size_t kSdirRegionOffset = kChunk5Offset + 0x14;

constexpr std::size_t kSampleIdOffset          = kSdirRegionOffset + 0x00;
constexpr std::size_t kSdirReserved0Offset     = kSdirRegionOffset + 0x02;
constexpr std::size_t kSampleOffsetFieldOffset = kSdirRegionOffset + 0x04;
constexpr std::size_t kUnknown0Offset          = kSdirRegionOffset + 0x08;
constexpr std::size_t kPitchOffset             = kSdirRegionOffset + 0x0C;
constexpr std::size_t kSdirReserved1Offset     = kSdirRegionOffset + 0x0D;
constexpr std::size_t kSampleRateOffset        = kSdirRegionOffset + 0x0E;
constexpr std::size_t kNumSamplesAndFmtOffset  = kSdirRegionOffset + 0x10;
constexpr std::size_t kLoopStartSampleOffset   = kSdirRegionOffset + 0x14;
constexpr std::size_t kLoopLengthSamplesOffset = kSdirRegionOffset + 0x18;
constexpr std::size_t kAdpcmParmOffsetOffset   = kSdirRegionOffset + 0x1C;

constexpr std::size_t kSentinelOffset = kSdirRegionOffset + 0x20; // 2x u16, both 0xFFFF

constexpr std::uint32_t kAdpcmParmOffsetValue = 0x24; // relative to kSdirRegionOffset
constexpr std::size_t kCoefsOffset = kSdirRegionOffset + kAdpcmParmOffsetValue;

constexpr std::size_t kBytesPerFrameOffset = kCoefsOffset + 0x00;
constexpr std::size_t kPsOffset            = kCoefsOffset + 0x02;
constexpr std::size_t kLoopPsOffset        = kCoefsOffset + 0x03;
constexpr std::size_t kHist2Offset         = kCoefsOffset + 0x04;
constexpr std::size_t kHist1Offset         = kCoefsOffset + 0x06;
constexpr std::size_t kCoefArrayOffset     = kCoefsOffset + 0x08; // 16 * int16
constexpr std::size_t kCoefArrayCount      = 16;

constexpr std::uint32_t kSngBaseOffsetValue = 0x60; // bank-relative; == end of coefs region
constexpr std::size_t kSngDataOffset = kChunk5Offset + kSngBaseOffsetValue;
constexpr std::size_t kSngDataSize   = 4;

class BeBuilder
{
public:
    void U8(std::uint8_t v) { bytes_.push_back(v); }

    void U16(std::uint16_t v)
    {
        bytes_.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
        bytes_.push_back(static_cast<std::uint8_t>(v & 0xFF));
    }

    void I16(std::int16_t v) { U16(static_cast<std::uint16_t>(v)); }

    void F32(float v)
    {
        std::uint32_t bits;
        std::memcpy(&bits, &v, sizeof(bits));
        U32(bits);
    }

    void U32(std::uint32_t v)
    {
        bytes_.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFF));
        bytes_.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFF));
        bytes_.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
        bytes_.push_back(static_cast<std::uint8_t>(v & 0xFF));
    }

    void Bytes(std::initializer_list<std::uint8_t> vs)
    {
        bytes_.insert(bytes_.end(), vs.begin(), vs.end());
    }

    void Fill(std::size_t count, std::uint8_t base)
    {
        for (std::size_t i = 0; i < count; ++i)
        {
            bytes_.push_back(static_cast<std::uint8_t>(base + i));
        }
    }

    void ExpectAt(std::size_t absoluteOffset) const
    {
        assert(bytes_.size() == absoluteOffset);
        (void)absoluteOffset;
    }

    const std::vector<std::uint8_t>& data() const { return bytes_; }

private:
    std::vector<std::uint8_t> bytes_;
};

std::vector<std::uint8_t> BuildBeMsmBytes()
{
    BeBuilder b;

    // Header
    b.ExpectAt(kMagicOffset);
    b.Bytes({'G', 'S', 'N', 'D'});

    b.ExpectAt(kVersionOffset);
    b.U32(2); // observed as 2 in every file checked

    b.ExpectAt(kFileSizeOffset);
    b.U32(static_cast<std::uint32_t>(kTotalFileSize)); // discarded on parse

    b.ExpectAt(kReserved0Offset);
    b.U32(0);

    b.ExpectAt(kChunkTableOffset);
    const std::uint32_t chunkOffsets[MsmContainer::kChunkCount] = {
        kChunk0Offset, kChunk1Offset, kChunk2Offset, kChunk3Offset, kChunk4Offset,
        kChunk5Offset, kChunk6Offset, kChunk7Offset, kChunk8Offset};
    const std::uint32_t chunkSizes[MsmContainer::kChunkCount] = {
        kChunk0Size, kChunk1Size, kChunk2Size, kChunk3Size, kChunk4Size,
        kChunk5Size, kChunk6Size, kChunk7Size, kChunk8Size};
    for (std::size_t i = 0; i < MsmContainer::kChunkCount; ++i)
    {
        b.U32(chunkOffsets[i]);
        b.U32(chunkSizes[i]);
    }

    b.ExpectAt(kHeaderPaddingOffset);
    b.Fill(kHeaderPaddingSize, 0xE0); // distinct pattern: verify preserved verbatim

    b.ExpectAt(kHeaderSize);
    static_assert(kHeaderSize == kChunk0Offset, "header size / chunk0 offset mismatch");

    // Chunk 0: MSM_INFO
    b.ExpectAt(kVoicesOffset);
    b.U8(0x01); // voices
    b.U8(0x02); // music
    b.U8(0x03); // sfx
    b.U8(0x04); // grpMax
    b.ExpectAt(kMusMaxOffset);
    b.U16(0x0203); // musMax
    b.U16(0x0405); // seMax
    b.ExpectAt(kMusChanMaxOffset);
    b.U8(0x08); // musChanMax
    b.U8(0x01); // stackDepthA
    b.U8(0x02); // stackDepthB
    b.U8(0x01); // surroundF
    b.ExpectAt(kInfoUnkCOffset);
    b.Bytes({0xC0, 0xC1}); // unkC, preserved verbatim
    b.ExpectAt(kAuxParamAOffset);
    b.U8(0x00); // auxParamA
    b.U8(0xFF); // auxParamB
    b.ExpectAt(kMinMemOffset);
    b.U32(0x00012345); // minMem
    b.U32(0x00180000);  // aramSize
    b.U32(0x00002000);  // grpBufSizeA
    b.U32(0x00001000);  // grpBufSizeB
    b.U32(0x00000800);  // dummyMusSize
    b.U32(0xDEADBEEF);  // unk24
    b.ExpectAt(kBaseGrpNumOffset);
    b.U8(0x03); // baseGrpNum
    b.ExpectAt(kBaseGrpOffset);
    b.Fill(kBaseGrpSize, 0x70); // baseGrp[23], preserved verbatim
    b.ExpectAt(kChunk1Offset);

    // Chunk 1: MSM_AUXPARAM (1 entry, type=ReverbHi)
    b.ExpectAt(kAuxTypeOffset);
    b.U8(0x00); // type: ReverbHi
    b.ExpectAt(kAuxPadOffset);
    b.Bytes({0xD0, 0xD1, 0xD2}); // pad, preserved verbatim
    b.ExpectAt(kAuxTempDisableFXOffset);
    b.U32(1); // tempDisableFX
    b.ExpectAt(kAuxColorationOffset);
    b.F32(0.5f);  // coloration
    b.F32(0.75f); // mix
    b.F32(1.0f);  // time
    b.F32(0.25f); // damping
    b.F32(0.1f);  // preDelay
    b.F32(2.0f);  // crosstalk
    b.ExpectAt(kAuxUnionTailOffset);
    b.Fill(kAuxUnionTailSize, 0x90); // unused union tail, preserved verbatim
    b.ExpectAt(kChunk2Offset);

    // Chunk 2: group directory (1 entry)
    b.ExpectAt(kGroupIdOffset);
    b.U16(0x1234); // groupId
    b.U8(0);        // stackNo (0 is a valid stack index, not "no data")
    b.U8(5);        // subGrpId
    b.ExpectAt(kBankOffsetOffset);
    b.U32(0);             // bankOffset, relative to chunk 5
    b.U32(kChunk5Size);   // bankSize
    b.U32(0);             // sampDataOffset, relative to chunk 6
    b.U32(kChunk6Size);   // sampDataSize
    b.ExpectAt(kGroupPaddingOffset);
    b.Fill(kGroupPaddingSize, 0x50); // preserved verbatim, not reverse engineered
    b.ExpectAt(kChunk3Offset);

    // Chunk 3: sequence directory (1 entry)
    b.ExpectAt(kSeqGroupIdOffset);
    b.U16(0x1234);        // sequenceGroupId
    b.U16(0x5678);        // reserved0
    b.U32(0);              // sngOffset, relative to this group's SNG base
    b.U32(kSngDataSize);   // sngSize
    b.ExpectAt(kSeqUnknownTailOffset);
    b.Bytes({0x20, 0x21, 0x22, 0x23});
    b.ExpectAt(kChunk4Offset);

    // Chunk 4: uncharted, raw
    b.Bytes({0x11, 0x22, 0x33, 0x44});
    b.ExpectAt(kChunk5Offset);

    // Chunk 5: this group's bank data
    b.ExpectAt(kPoolOffsetFieldOffset);
    b.U32(0x10);                // poolOffset, relative to this header
    b.U32(0x12);                // projOffset
    b.U32(0x14);                // sdirOffset
    b.U32(kSngBaseOffsetValue); // sngBaseOffset

    b.ExpectAt(kPoolDataOffset);
    b.Bytes({0xAA, 0xBB});
    b.ExpectAt(kProjDataOffset);
    b.Bytes({0xCC, 0xDD});

    b.ExpectAt(kSampleIdOffset);
    b.U16(0x0001); // sampleId
    b.U16(0x0000); // reserved0
    b.ExpectAt(kSampleOffsetFieldOffset);
    b.U32(0x00000000); // sampleOffset, relative to chunk 6
    b.U32(0x00000000); // unknown0
    b.ExpectAt(kPitchOffset);
    b.U8(60); // pitch: MIDI middle C
    b.U8(0);  // reserved1
    b.ExpectAt(kSampleRateOffset);
    b.U16(0x7D00); // sampleRate: 32000
    b.ExpectAt(kNumSamplesAndFmtOffset);
    b.U32(0x05000100); // top byte = format 0x05, low 24 bits = 0x000100 samples
    b.ExpectAt(kLoopStartSampleOffset);
    b.U32(0x00000010);
    b.ExpectAt(kLoopLengthSamplesOffset);
    b.U32(0x00000020);
    b.ExpectAt(kAdpcmParmOffsetOffset);
    b.U32(kAdpcmParmOffsetValue);

    b.ExpectAt(kSentinelOffset);
    b.U16(0xFFFF);
    b.U16(0xFFFF);

    b.ExpectAt(kCoefsOffset);
    b.U16(8);      // bytesPerFrame
    b.U8(0x02);    // ps
    b.U8(0x03);    // loopPs
    b.ExpectAt(kHist2Offset);
    b.I16(-5);   // hist2
    b.I16(300);  // hist1
    b.ExpectAt(kCoefArrayOffset);
    for (std::size_t i = 0; i < kCoefArrayCount; ++i)
    {
        b.I16(static_cast<std::int16_t>(0x1000 + i));
    }

    b.ExpectAt(kSngDataOffset);
    b.Bytes({0x30, 0x31, 0x32, 0x33});
    b.ExpectAt(kChunk6Offset);

    // Chunk 6: this group's sample data, raw
    b.Bytes({0x40, 0x41, 0x42, 0x43, 0x44, 0x45});
    b.ExpectAt(kChunk7Offset);

    // Chunk 7: uncharted, raw
    b.Bytes({0x55, 0x66, 0x77, 0x88});
    b.ExpectAt(kChunk8Offset);

    // Chunk 8: uncharted, raw
    b.Bytes({0x99, 0xA0, 0xB0, 0xC0});
    b.ExpectAt(kTotalFileSize);

    return b.data();
}

void WriteTestFile(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);

    if (!out.is_open())
    {
        throw std::runtime_error("test setup: failed to create '" + path.string() + "'");
    }

    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));

    if (!out)
    {
        throw std::runtime_error("test setup: failed to write '" + path.string() + "'");
    }
}

std::vector<std::uint8_t> ReadFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);

    if (!in.is_open())
    {
        throw std::runtime_error("test: failed to open '" + path.string() + "'");
    }

    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void Assert16Swapped(
    const std::vector<std::uint8_t>& be, const std::vector<std::uint8_t>& le, std::size_t offset)
{
    assert(le[offset + 0] == be[offset + 1]);
    assert(le[offset + 1] == be[offset + 0]);
}

void Assert32Swapped(
    const std::vector<std::uint8_t>& be, const std::vector<std::uint8_t>& le, std::size_t offset)
{
    assert(le[offset + 0] == be[offset + 3]);
    assert(le[offset + 1] == be[offset + 2]);
    assert(le[offset + 2] == be[offset + 1]);
    assert(le[offset + 3] == be[offset + 0]);
}

void AssertBytesUnchanged(
    const std::vector<std::uint8_t>& be,
    const std::vector<std::uint8_t>& le,
    std::size_t offset,
    std::size_t size)
{
    for (std::size_t i = 0; i < size; ++i)
    {
        assert(le[offset + i] == be[offset + i]);
    }
}

void AssertMsmEqual(const MsmContainer& a, const MsmContainer& b)
{
    assert(a.version == b.version);
    assert(a.reserved0 == b.reserved0);
    assert(a.chunkOffsets == b.chunkOffsets);
    assert(a.chunkSizes == b.chunkSizes);
    assert(a.headerPadding == b.headerPadding);

    assert(a.info.voices == b.info.voices);
    assert(a.info.music == b.info.music);
    assert(a.info.sfx == b.info.sfx);
    assert(a.info.grpMax == b.info.grpMax);
    assert(a.info.musMax == b.info.musMax);
    assert(a.info.seMax == b.info.seMax);
    assert(a.info.musChanMax == b.info.musChanMax);
    assert(a.info.stackDepthA == b.info.stackDepthA);
    assert(a.info.stackDepthB == b.info.stackDepthB);
    assert(a.info.surroundF == b.info.surroundF);
    assert(a.info.unkC == b.info.unkC);
    assert(a.info.auxParamA == b.info.auxParamA);
    assert(a.info.auxParamB == b.info.auxParamB);
    assert(a.info.minMem == b.info.minMem);
    assert(a.info.aramSize == b.info.aramSize);
    assert(a.info.grpBufSizeA == b.info.grpBufSizeA);
    assert(a.info.grpBufSizeB == b.info.grpBufSizeB);
    assert(a.info.dummyMusSize == b.info.dummyMusSize);
    assert(a.info.unk24 == b.info.unk24);
    assert(a.info.baseGrpNum == b.info.baseGrpNum);
    assert(a.info.baseGrp == b.info.baseGrp);

    assert(a.auxParams.size() == b.auxParams.size());
    for (std::size_t i = 0; i < a.auxParams.size(); ++i)
    {
        const auto& xa = a.auxParams[i];
        const auto& xb = b.auxParams[i];
        assert(xa.type == xb.type);
        assert(xa.pad == xb.pad);
        assert(xa.revHi.tempDisableFX == xb.revHi.tempDisableFX);
        assert(xa.revHi.coloration == xb.revHi.coloration);
        assert(xa.revHi.mix == xb.revHi.mix);
        assert(xa.revHi.time == xb.revHi.time);
        assert(xa.revHi.damping == xb.revHi.damping);
        assert(xa.revHi.preDelay == xb.revHi.preDelay);
        assert(xa.revHi.crosstalk == xb.revHi.crosstalk);
        assert(xa.unionTail == xb.unionTail);
    }
    assert(a.chunk4Raw == b.chunk4Raw);
    assert(a.chunk7Raw == b.chunk7Raw);
    assert(a.chunk8Raw == b.chunk8Raw);

    assert(a.groupDirectory.size() == b.groupDirectory.size());
    for (std::size_t i = 0; i < a.groupDirectory.size(); ++i)
    {
        const auto& ga = a.groupDirectory[i];
        const auto& gb = b.groupDirectory[i];
        assert(ga.groupId == gb.groupId);
        assert(ga.stackNo == gb.stackNo);
        assert(ga.subGrpId == gb.subGrpId);
        assert(ga.bankOffset == gb.bankOffset);
        assert(ga.bankSize == gb.bankSize);
        assert(ga.sampDataOffset == gb.sampDataOffset);
        assert(ga.sampDataSize == gb.sampDataSize);
        assert(ga.padding == gb.padding);
    }

    assert(a.sequenceDirectory.size() == b.sequenceDirectory.size());
    for (std::size_t i = 0; i < a.sequenceDirectory.size(); ++i)
    {
        const auto& sa = a.sequenceDirectory[i];
        const auto& sb = b.sequenceDirectory[i];
        assert(sa.sequenceGroupId == sb.sequenceGroupId);
        assert(sa.reserved0 == sb.reserved0);
        assert(sa.sngOffset == sb.sngOffset);
        assert(sa.sngSize == sb.sngSize);
        assert(sa.unknownTail == sb.unknownTail);
    }

    assert(a.groups.size() == b.groups.size());
    for (std::size_t i = 0; i < a.groups.size(); ++i)
    {
        const auto& grpA = a.groups[i];
        const auto& grpB = b.groups[i];

        assert(grpA.header.poolOffset == grpB.header.poolOffset);
        assert(grpA.header.projOffset == grpB.header.projOffset);
        assert(grpA.header.sdirOffset == grpB.header.sdirOffset);
        assert(grpA.header.sngBaseOffset == grpB.header.sngBaseOffset);

        assert(grpA.poolData == grpB.poolData);
        assert(grpA.projData == grpB.projData);
        assert(grpA.sngData == grpB.sngData);
        assert(grpA.sampData == grpB.sampData);

        assert(grpA.sdirSamples.size() == grpB.sdirSamples.size());
        for (std::size_t j = 0; j < grpA.sdirSamples.size(); ++j)
        {
            const auto& sampA = grpA.sdirSamples[j];
            const auto& sampB = grpB.sdirSamples[j];

            assert(sampA.entry.sampleId == sampB.entry.sampleId);
            assert(sampA.entry.reserved0 == sampB.entry.reserved0);
            assert(sampA.entry.sampleOffset == sampB.entry.sampleOffset);
            assert(sampA.entry.unknown0 == sampB.entry.unknown0);
            assert(sampA.entry.pitch == sampB.entry.pitch);
            assert(sampA.entry.reserved1 == sampB.entry.reserved1);
            assert(sampA.entry.sampleRate == sampB.entry.sampleRate);
            assert(sampA.entry.numSamplesAndFmt == sampB.entry.numSamplesAndFmt);
            assert(sampA.entry.loopStartSample == sampB.entry.loopStartSample);
            assert(sampA.entry.loopLengthSamples == sampB.entry.loopLengthSamples);
            assert(sampA.entry.adpcmParmOffset == sampB.entry.adpcmParmOffset);

            assert(sampA.coefs.bytesPerFrame == sampB.coefs.bytesPerFrame);
            assert(sampA.coefs.ps == sampB.coefs.ps);
            assert(sampA.coefs.loopPs == sampB.coefs.loopPs);
            assert(sampA.coefs.hist2 == sampB.coefs.hist2);
            assert(sampA.coefs.hist1 == sampB.coefs.hist1);
            assert(sampA.coefs.coefs == sampB.coefs.coefs);
        }
    }
}

} // namespace

int main()
{
    const std::filesystem::path testFile =
        std::filesystem::temp_directory_path() / "esfa_msm_gap_test.msm";

    const std::filesystem::path roundtripFile =
        std::filesystem::temp_directory_path() / "esfa_msm_gap_roundtrip.msm";

    try
    {
        WriteTestFile(testFile, BuildBeMsmBytes());

        esfa::interface::Registry registry;
        gcesfa::RegisterDefaultFormats(registry);

        esfa::interface::AssetMeta meta;
        meta.name = "test_msm";
        meta.offset = 0;
        meta.size = kTotalFileSize;
        meta.sourceFile = testFile;

        auto fileStream = std::make_shared<esfa::stream::FileStream>(
            testFile, esfa::stream::FileMode::Read);

        auto bounded = std::make_shared<esfa::stream::BoundedStream>(
            fileStream, meta.offset, meta.size);

        esfa::binary::Reader reader(bounded);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        std::any ctx;

        auto parsed = registry.Parse("msm", reader, meta, ctx);
        auto beMsm = std::static_pointer_cast<MsmContainer>(parsed);

        // Semantic sanity checks on the BE parse
        assert(beMsm->version == 2);
        assert(beMsm->reserved0 == 0);

        const std::uint32_t expectedOffsets[MsmContainer::kChunkCount] = {
            kChunk0Offset, kChunk1Offset, kChunk2Offset, kChunk3Offset, kChunk4Offset,
            kChunk5Offset, kChunk6Offset, kChunk7Offset, kChunk8Offset};
        const std::uint32_t expectedSizes[MsmContainer::kChunkCount] = {
            kChunk0Size, kChunk1Size, kChunk2Size, kChunk3Size, kChunk4Size,
            kChunk5Size, kChunk6Size, kChunk7Size, kChunk8Size};
        for (std::size_t i = 0; i < MsmContainer::kChunkCount; ++i)
        {
            assert(beMsm->chunkOffsets[i] == expectedOffsets[i]);
            assert(beMsm->chunkSizes[i] == expectedSizes[i]);
        }

        assert(beMsm->info.voices == 0x01);
        assert(beMsm->info.music == 0x02);
        assert(beMsm->info.sfx == 0x03);
        assert(beMsm->info.grpMax == 0x04);
        assert(beMsm->info.musMax == 0x0203);
        assert(beMsm->info.seMax == 0x0405);
        assert(beMsm->info.musChanMax == 0x08);
        assert(beMsm->info.stackDepthA == 0x01);
        assert(beMsm->info.stackDepthB == 0x02);
        assert(beMsm->info.surroundF == 0x01);
        assert((beMsm->info.unkC == std::array<std::uint8_t, 2>{0xC0, 0xC1}));
        assert(beMsm->info.auxParamA == 0x00);
        assert(static_cast<std::uint8_t>(beMsm->info.auxParamB) == 0xFF);
        assert(beMsm->info.minMem == 0x00012345);
        assert(beMsm->info.aramSize == 0x00180000);
        assert(beMsm->info.grpBufSizeA == 0x00002000);
        assert(beMsm->info.grpBufSizeB == 0x00001000);
        assert(beMsm->info.dummyMusSize == 0x00000800);
        assert(static_cast<std::uint32_t>(beMsm->info.unk24) == 0xDEADBEEF);
        assert(beMsm->info.baseGrpNum == 0x03);
        {
            std::array<std::int8_t, 23> expectedBaseGrp{};
            for (std::size_t i = 0; i < expectedBaseGrp.size(); ++i)
            {
                expectedBaseGrp[i] = static_cast<std::int8_t>(0x70 + i);
            }
            assert(beMsm->info.baseGrp == expectedBaseGrp);
        }

        assert(beMsm->auxParams.size() == 1);
        {
            const auto& aux = beMsm->auxParams[0];
            assert(static_cast<int>(aux.type) == 0);
            assert((aux.pad == std::array<std::uint8_t, 3>{0xD0, 0xD1, 0xD2}));
            assert(aux.revHi.tempDisableFX == 1);
            assert(aux.revHi.coloration == 0.5f);
            assert(aux.revHi.mix == 0.75f);
            assert(aux.revHi.time == 1.0f);
            assert(aux.revHi.damping == 0.25f);
            assert(aux.revHi.preDelay == 0.1f);
            assert(aux.revHi.crosstalk == 2.0f);
            {
                std::vector<std::uint8_t> expectedTail(kAuxUnionTailSize);
                for (std::size_t i = 0; i < expectedTail.size(); ++i)
                {
                    expectedTail[i] = static_cast<std::uint8_t>(0x90 + i);
                }
                assert(aux.unionTail == expectedTail);
            }
        }
        assert((beMsm->chunk4Raw == std::vector<std::uint8_t>{0x11, 0x22, 0x33, 0x44}));
        assert((beMsm->chunk7Raw == std::vector<std::uint8_t>{0x55, 0x66, 0x77, 0x88}));
        assert((beMsm->chunk8Raw == std::vector<std::uint8_t>{0x99, 0xA0, 0xB0, 0xC0}));

        assert(beMsm->groupDirectory.size() == 1);
        {
            const auto& g = beMsm->groupDirectory[0];
            assert(g.groupId == 0x1234);
            assert(g.stackNo == 0);
            assert(g.subGrpId == 5);
            assert(g.bankOffset == 0);
            assert(g.bankSize == kChunk5Size);
            assert(g.sampDataOffset == 0);
            assert(g.sampDataSize == kChunk6Size);
        }

        assert(beMsm->sequenceDirectory.size() == 1);
        {
            const auto& s = beMsm->sequenceDirectory[0];
            assert(s.sequenceGroupId == 0x1234);
            assert(s.reserved0 == 0x5678);
            assert(s.sngOffset == 0);
            assert(s.sngSize == kSngDataSize);
        }

        assert(beMsm->groups.size() == 1);
        {
            const auto& grp = beMsm->groups[0];
            assert(grp.header.poolOffset == 0x10);
            assert(grp.header.projOffset == 0x12);
            assert(grp.header.sdirOffset == 0x14);
            assert(grp.header.sngBaseOffset == kSngBaseOffsetValue);
            assert((grp.poolData == std::vector<std::uint8_t>{0xAA, 0xBB}));
            assert((grp.projData == std::vector<std::uint8_t>{0xCC, 0xDD}));
            assert((grp.sngData == std::vector<std::uint8_t>{0x30, 0x31, 0x32, 0x33}));
            assert((grp.sampData ==
                    std::vector<std::uint8_t>{0x40, 0x41, 0x42, 0x43, 0x44, 0x45}));

            assert(grp.sdirSamples.size() == 1);
            const auto& samp = grp.sdirSamples[0];
            assert(samp.entry.sampleId == 1);
            assert(samp.entry.sampleRate == 0x7D00);
            assert(samp.entry.numSamplesAndFmt == 0x05000100);
            assert(samp.entry.pitch == 60);
            assert(samp.entry.adpcmParmOffset == kAdpcmParmOffsetValue);
            assert(samp.coefs.bytesPerFrame == 8);
            assert(samp.coefs.hist2 == -5);
            assert(samp.coefs.hist1 == 300);
            assert(samp.coefs.coefs[0] == 0x1000);
            assert(samp.coefs.coefs[15] == 0x100F);
        }

        // Export to LE, verify same size/layout
        auto outFileStream = std::make_shared<esfa::stream::FileStream>(
            roundtripFile, esfa::stream::FileMode::Write);

        auto outBounded = std::make_shared<esfa::stream::BoundedStream>(
            outFileStream, 0, meta.size);

        esfa::binary::Writer writer(outBounded);
        writer.SetEndianness(esfa::bit::Endianness::Little);

        registry.Export("msm", writer, beMsm, ctx);
        writer.Close();

        assert(std::filesystem::file_size(roundtripFile) == kTotalFileSize);

        const auto beBytes = ReadFile(testFile);
        const auto leBytes = ReadFile(roundtripFile);

        assert(beBytes.size() == kTotalFileSize);
        assert(leBytes.size() == kTotalFileSize);

        // Magic is untouched ASCII, never swapped.
        AssertBytesUnchanged(beBytes, leBytes, kMagicOffset, 4);

        // Header
        Assert32Swapped(beBytes, leBytes, kVersionOffset);

        // kFileSizeOffset is recomputed at export from writer.GetLength(),
        // not round-tripped from input. It reflects the bounded stream length,
        // not the write cursor.
        assert(leBytes[kFileSizeOffset + 0] == static_cast<std::uint8_t>(kTotalFileSize & 0xFF));
        assert(leBytes[kFileSizeOffset + 1] ==
               static_cast<std::uint8_t>((kTotalFileSize >> 8) & 0xFF));
        assert(leBytes[kFileSizeOffset + 2] ==
               static_cast<std::uint8_t>((kTotalFileSize >> 16) & 0xFF));
        assert(leBytes[kFileSizeOffset + 3] ==
               static_cast<std::uint8_t>((kTotalFileSize >> 24) & 0xFF));

        Assert32Swapped(beBytes, leBytes, kReserved0Offset);

        for (std::size_t i = 0; i < MsmContainer::kChunkCount; ++i)
        {
            Assert32Swapped(beBytes, leBytes, kChunkTableOffset + i * 8);
            Assert32Swapped(beBytes, leBytes, kChunkTableOffset + i * 8 + 4);
        }

        AssertBytesUnchanged(beBytes, leBytes, kHeaderPaddingOffset, kHeaderPaddingSize);

        // Chunk 0: MSM_INFO. Multi-byte fields swap; s8 fields and opaque
        // arrays (unkC, baseGrp) don't.
        assert(leBytes[kVoicesOffset] == beBytes[kVoicesOffset]);
        assert(leBytes[kMusicOffset] == beBytes[kMusicOffset]);
        assert(leBytes[kSfxOffset] == beBytes[kSfxOffset]);
        assert(leBytes[kGrpMaxOffset] == beBytes[kGrpMaxOffset]);
        Assert16Swapped(beBytes, leBytes, kMusMaxOffset);
        Assert16Swapped(beBytes, leBytes, kSeMaxOffset);
        assert(leBytes[kMusChanMaxOffset] == beBytes[kMusChanMaxOffset]);
        assert(leBytes[kStackDepthAOffset] == beBytes[kStackDepthAOffset]);
        assert(leBytes[kStackDepthBOffset] == beBytes[kStackDepthBOffset]);
        assert(leBytes[kSurroundFOffset] == beBytes[kSurroundFOffset]);
        AssertBytesUnchanged(beBytes, leBytes, kInfoUnkCOffset, kInfoUnkCSize);
        assert(leBytes[kAuxParamAOffset] == beBytes[kAuxParamAOffset]);
        assert(leBytes[kAuxParamBOffset] == beBytes[kAuxParamBOffset]);
        Assert32Swapped(beBytes, leBytes, kMinMemOffset);
        Assert32Swapped(beBytes, leBytes, kAramSizeOffset);
        Assert32Swapped(beBytes, leBytes, kGrpBufSizeAOffset);
        Assert32Swapped(beBytes, leBytes, kGrpBufSizeBOffset);
        Assert32Swapped(beBytes, leBytes, kDummyMusSizeOffset);
        Assert32Swapped(beBytes, leBytes, kInfoUnk24Offset);
        assert(leBytes[kBaseGrpNumOffset] == beBytes[kBaseGrpNumOffset]);
        AssertBytesUnchanged(beBytes, leBytes, kBaseGrpOffset, kBaseGrpSize);

        // Chunk 1: MSM_AUXPARAM. type is single-byte, pad opaque, ReverbHi
        // fields (u32/f32) all swap.
        assert(leBytes[kAuxTypeOffset] == beBytes[kAuxTypeOffset]);
        AssertBytesUnchanged(beBytes, leBytes, kAuxPadOffset, kAuxPadSize);
        Assert32Swapped(beBytes, leBytes, kAuxTempDisableFXOffset);
        Assert32Swapped(beBytes, leBytes, kAuxColorationOffset);
        Assert32Swapped(beBytes, leBytes, kAuxMixOffset);
        Assert32Swapped(beBytes, leBytes, kAuxTimeOffset);
        Assert32Swapped(beBytes, leBytes, kAuxDampingOffset);
        Assert32Swapped(beBytes, leBytes, kAuxPreDelayOffset);
        Assert32Swapped(beBytes, leBytes, kAuxCrosstalkOffset);
        AssertBytesUnchanged(beBytes, leBytes, kAuxUnionTailOffset, kAuxUnionTailSize);

        // Chunk 4/7/8: opaque, never swapped
        AssertBytesUnchanged(beBytes, leBytes, kChunk4Offset, kChunk4Size);
        AssertBytesUnchanged(beBytes, leBytes, kChunk7Offset, kChunk7Size);
        AssertBytesUnchanged(beBytes, leBytes, kChunk8Offset, kChunk8Size);

        // Chunk 2: group directory
        Assert16Swapped(beBytes, leBytes, kGroupIdOffset);
        assert(leBytes[kStackNoOffset] == beBytes[kStackNoOffset]);
        assert(leBytes[kSubGrpIdOffset] == beBytes[kSubGrpIdOffset]);
        Assert32Swapped(beBytes, leBytes, kBankOffsetOffset);
        Assert32Swapped(beBytes, leBytes, kBankSizeOffset);
        Assert32Swapped(beBytes, leBytes, kSampDataOffsetOffset);
        Assert32Swapped(beBytes, leBytes, kSampDataSizeOffset);
        AssertBytesUnchanged(beBytes, leBytes, kGroupPaddingOffset, kGroupPaddingSize);

        // Chunk 3: sequence directory
        Assert16Swapped(beBytes, leBytes, kSeqGroupIdOffset);
        Assert16Swapped(beBytes, leBytes, kSeqReserved0Offset);
        Assert32Swapped(beBytes, leBytes, kSngOffsetOffset);
        Assert32Swapped(beBytes, leBytes, kSngSizeOffset);
        AssertBytesUnchanged(beBytes, leBytes, kSeqUnknownTailOffset, kSeqUnknownTailSize);

        // Chunk 5: group header
        Assert32Swapped(beBytes, leBytes, kPoolOffsetFieldOffset);
        Assert32Swapped(beBytes, leBytes, kProjOffsetFieldOffset);
        Assert32Swapped(beBytes, leBytes, kSdirOffsetFieldOffset);
        Assert32Swapped(beBytes, leBytes, kSngBaseOffsetFieldOffset);

        // pool/proj data are opaque byte blobs, never swapped.
        AssertBytesUnchanged(beBytes, leBytes, kPoolDataOffset, kPoolDataSize);
        AssertBytesUnchanged(beBytes, leBytes, kProjDataOffset, kProjDataSize);

        // .sdir entry
        Assert16Swapped(beBytes, leBytes, kSampleIdOffset);
        Assert16Swapped(beBytes, leBytes, kSdirReserved0Offset);
        Assert32Swapped(beBytes, leBytes, kSampleOffsetFieldOffset);
        Assert32Swapped(beBytes, leBytes, kUnknown0Offset);
        assert(leBytes[kPitchOffset] == beBytes[kPitchOffset]);
        assert(leBytes[kSdirReserved1Offset] == beBytes[kSdirReserved1Offset]);
        Assert16Swapped(beBytes, leBytes, kSampleRateOffset);
        Assert32Swapped(beBytes, leBytes, kNumSamplesAndFmtOffset);
        Assert32Swapped(beBytes, leBytes, kLoopStartSampleOffset);
        Assert32Swapped(beBytes, leBytes, kLoopLengthSamplesOffset);
        Assert32Swapped(beBytes, leBytes, kAdpcmParmOffsetOffset);

        // Sentinel (0xFFFF, 0xFFFF): swap-invariant, just confirm it survived.
        assert(leBytes[kSentinelOffset + 0] == 0xFF);
        assert(leBytes[kSentinelOffset + 1] == 0xFF);
        assert(leBytes[kSentinelOffset + 2] == 0xFF);
        assert(leBytes[kSentinelOffset + 3] == 0xFF);

        // ADPCM coefficients
        Assert16Swapped(beBytes, leBytes, kBytesPerFrameOffset);
        assert(leBytes[kPsOffset] == beBytes[kPsOffset]);
        assert(leBytes[kLoopPsOffset] == beBytes[kLoopPsOffset]);
        Assert16Swapped(beBytes, leBytes, kHist2Offset);
        Assert16Swapped(beBytes, leBytes, kHist1Offset);
        for (std::size_t i = 0; i < kCoefArrayCount; ++i)
        {
            Assert16Swapped(beBytes, leBytes, kCoefArrayOffset + i * 2);
        }

        // .sng blob: opaque, never swapped.
        AssertBytesUnchanged(beBytes, leBytes, kSngDataOffset, kSngDataSize);

        // Chunk 6: sample data, opaque
        AssertBytesUnchanged(beBytes, leBytes, kChunk6Offset, kChunk6Size);

        // Reparse the LE file and confirm full semantic equality
        auto reparsedFileStream = std::make_shared<esfa::stream::FileStream>(
            roundtripFile, esfa::stream::FileMode::Read);

        auto reparsedBounded = std::make_shared<esfa::stream::BoundedStream>(
            reparsedFileStream, 0, meta.size);

        esfa::binary::Reader reparsedReader(reparsedBounded);
        reparsedReader.SetEndianness(esfa::bit::Endianness::Little);

        auto reparsed = registry.Parse("msm", reparsedReader, meta, ctx);
        auto leMsm = std::static_pointer_cast<MsmContainer>(reparsed);

        AssertMsmEqual(*beMsm, *leMsm);

        std::filesystem::remove(testFile);
        std::filesystem::remove(roundtripFile);

        std::cout << "msm_gap_test: all assertions passed\n";
        return 0;
    }
    catch (...)
    {
        std::filesystem::remove(testFile);
        std::filesystem::remove(roundtripFile);
        throw;
    }
}
