// test/test_msm.cpp
//
// Verifies MSM (GSND) endian conversion
// The resulting LE file must:
//  1. Have the same size/layout as the BE file (chunk offset/size values are
//     retained by ExportMsm, not recomputed).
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
#include <system_error>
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

constexpr std::uint32_t kSngBaseOffsetValue = 0x210;
constexpr std::uint32_t kSongArrSize         = 0x342;
constexpr std::uint32_t kGroupSongOffset     = 4;
constexpr std::uint32_t kDummySongOffset     = 8;
constexpr std::uint32_t kGroupSngSize        = kGroupSongOffset + kSongArrSize;
constexpr std::uint32_t kGroupBankOffset     = 4;
constexpr std::uint32_t kGroupBankSize       = kSngBaseOffsetValue + kGroupSngSize;
constexpr std::uint32_t kGroupSampleOffset   = 8;
constexpr std::uint32_t kGroupSampleSize     = 6;

// Chunk file-absolute layout.
constexpr std::uint32_t kChunk0Offset = 0x60, kChunk0Size = 0x40; // MSM_INFO
constexpr std::uint32_t kChunk1Offset = 0xA0, kChunk1Size = 0x50; // 2 MSM_AUXPARAM entries
constexpr std::uint32_t kChunk2Offset = 0xF0, kChunk2Size = 0x20; // 1 group dir entry
constexpr std::uint32_t kChunk3Offset = 0x110, kChunk3Size = 0x20;  // 2 MSM_MUS entries
constexpr std::uint32_t kChunk4Offset = 0x130, kChunk4Size = 0x10; // 1 MSM_SE entry
constexpr std::uint32_t kChunk5Offset = 0x140;
constexpr std::uint32_t kChunk5Size   = kGroupBankOffset + kGroupBankSize;
constexpr std::uint32_t kChunk6Offset = kChunk5Offset + kChunk5Size;
constexpr std::uint32_t kChunk6Size   = kGroupSampleOffset + kGroupSampleSize;
constexpr std::uint32_t kChunk7Offset = kChunk6Offset + kChunk6Size;
constexpr std::uint32_t kChunk7Size   = kDummySongOffset + kSongArrSize;
constexpr std::uint32_t kChunk8Offset = kChunk7Offset + kChunk7Size;
constexpr std::uint32_t kChunk8Size   = 4;

constexpr std::size_t kTotalFileSize = kChunk8Offset + kChunk8Size; // 0x9F6

// Chunk 1 (MSM_AUXPARAM, ReverbHi and ReverbStd entries), file-absolute field offsets.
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
constexpr std::size_t kAuxEntrySize            = 0x28;
constexpr std::size_t kAuxStdOffset             = kChunk1Offset + kAuxEntrySize;
constexpr std::size_t kAuxStdTypeOffset         = kAuxStdOffset + 0x00;
constexpr std::size_t kAuxStdPadOffset          = kAuxStdOffset + 0x01;
constexpr std::size_t kAuxStdTempDisableFXOffset = kAuxStdOffset + 0x04;
constexpr std::size_t kAuxStdColorationOffset   = kAuxStdOffset + 0x08;
constexpr std::size_t kAuxStdMixOffset           = kAuxStdOffset + 0x0C;
constexpr std::size_t kAuxStdTimeOffset          = kAuxStdOffset + 0x10;
constexpr std::size_t kAuxStdDampingOffset       = kAuxStdOffset + 0x14;
constexpr std::size_t kAuxStdPreDelayOffset      = kAuxStdOffset + 0x18;
constexpr std::size_t kAuxStdCrosstalkOffset     = kAuxStdOffset + 0x1C;
constexpr std::size_t kAuxStdUnionTailOffset     = kAuxStdOffset + 0x20;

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
constexpr std::size_t kSoundGroupIdOffset   = kChunk3Offset + 0x00;
constexpr std::size_t kSeqSongIdOffset      = kChunk3Offset + 0x02;
constexpr std::size_t kSongOffsetFieldOffset = kChunk3Offset + 0x04;
constexpr std::size_t kSongSizeFieldOffset   = kChunk3Offset + 0x08;
constexpr std::size_t kSeqSongGroupOffset = kChunk3Offset + 0x0C;
constexpr std::size_t kSeqVolumeOffset    = kChunk3Offset + 0x0D;
constexpr std::size_t kSeqPaddingOffset   = kChunk3Offset + 0x0E;
constexpr std::size_t kSeqPaddingSize     = 2;
constexpr std::size_t kDummySeqOffset       = kChunk3Offset + 0x10;

// Chunk 4 (MSM_SE), file-absolute field offsets.
constexpr std::size_t kSeGroupIdOffset   = kChunk4Offset + 0x00;
constexpr std::size_t kSeEffectIdOffset  = kChunk4Offset + 0x02;
constexpr std::size_t kSeVolumeOffset    = kChunk4Offset + 0x04;
constexpr std::size_t kSePanOffset       = kChunk4Offset + 0x05;
constexpr std::size_t kSePitchBendOffset = kChunk4Offset + 0x06;
constexpr std::size_t kSeSpanOffset      = kChunk4Offset + 0x08;
constexpr std::size_t kSeReverbOffset    = kChunk4Offset + 0x09;
constexpr std::size_t kSeChorusOffset    = kChunk4Offset + 0x0A;
constexpr std::size_t kSeEmitterOffset   = kChunk4Offset + 0x0B;
constexpr std::size_t kSeComponentOffset = kChunk4Offset + 0x0C;
constexpr std::size_t kSePaddingOffset   = kChunk4Offset + 0x0D;
constexpr std::size_t kSePaddingSize     = 3;

// Chunk 5 (bank / group data), file-absolute field offsets.
constexpr std::size_t kGroupBankFileOffset      = kChunk5Offset + kGroupBankOffset;
constexpr std::size_t kPoolOffsetFieldOffset    = kGroupBankFileOffset + 0x00;
constexpr std::size_t kProjOffsetFieldOffset    = kGroupBankFileOffset + 0x04;
constexpr std::size_t kSdirOffsetFieldOffset    = kGroupBankFileOffset + 0x08;
constexpr std::size_t kSngBaseOffsetFieldOffset = kGroupBankFileOffset + 0x0C;

constexpr std::uint32_t kPoolOffsetValue = 0x10;
constexpr std::uint32_t kPoolDataSize    = 0x70;
constexpr std::uint32_t kProjOffsetValue = kPoolOffsetValue + kPoolDataSize;
constexpr std::uint32_t kProjDataSize    = 0x144;
constexpr std::uint32_t kSdirOffsetValue = kProjOffsetValue + kProjDataSize;
constexpr std::size_t kPoolDataOffset    = kGroupBankFileOffset + kPoolOffsetValue;
constexpr std::size_t kProjDataOffset    = kGroupBankFileOffset + kProjOffsetValue;

constexpr std::size_t kPoolMacroRelative  = 0x10;
constexpr std::size_t kPoolCurveRelative  = 0x2C;
constexpr std::size_t kPoolKeymapRelative = 0x40;
constexpr std::size_t kPoolLayerRelative  = 0x54;
constexpr std::size_t kPoolMacroOffset    = kPoolDataOffset + kPoolMacroRelative;
constexpr std::size_t kPoolCurveOffset    = kPoolDataOffset + kPoolCurveRelative;
constexpr std::size_t kPoolKeymapOffset   = kPoolDataOffset + kPoolKeymapRelative;
constexpr std::size_t kPoolLayerOffset    = kPoolDataOffset + kPoolLayerRelative;

constexpr std::size_t kProjNodeSize           = 0x28;
constexpr std::size_t kProjSecondNodeRelative = kProjNodeSize;
constexpr std::size_t kProjSentinelRelative   = 2 * kProjNodeSize;
constexpr std::size_t kProjMacroListRelative  = 0x54;
constexpr std::size_t kProjSampleListRelative = 0x58;
constexpr std::size_t kProjCurveListRelative  = 0x5E;
constexpr std::size_t kProjKeymapListRelative = 0x62;
constexpr std::size_t kProjLayerListRelative  = 0x66;
constexpr std::size_t kProjNormalPageRelative = 0x70;
constexpr std::size_t kProjDrumPageRelative   = 0x80;
constexpr std::size_t kProjMidiSetupRelative  = 0x90;
constexpr std::size_t kProjFxDataRelative     = 0x100;
constexpr std::size_t kProjFxTrapRelative     = kProjSecondNodeRelative + kProjFxDataRelative;
constexpr std::size_t kProjFxDataSize         = 0x0E;
constexpr std::size_t kProjFirstNodeOffset    = kProjDataOffset;
constexpr std::size_t kProjSecondNodeOffset   = kProjDataOffset + kProjSecondNodeRelative;
constexpr std::size_t kProjSentinelOffset     = kProjDataOffset + kProjSentinelRelative;
constexpr std::size_t kProjMacroListOffset    = kProjDataOffset + kProjMacroListRelative;
constexpr std::size_t kProjSampleListOffset   = kProjDataOffset + kProjSampleListRelative;
constexpr std::size_t kProjCurveListOffset    = kProjDataOffset + kProjCurveListRelative;
constexpr std::size_t kProjKeymapListOffset   = kProjDataOffset + kProjKeymapListRelative;
constexpr std::size_t kProjLayerListOffset    = kProjDataOffset + kProjLayerListRelative;
constexpr std::size_t kProjNormalPageOffset   = kProjDataOffset + kProjNormalPageRelative;
constexpr std::size_t kProjDrumPageOffset     = kProjDataOffset + kProjDrumPageRelative;
constexpr std::size_t kProjMidiSetupOffset    = kProjDataOffset + kProjMidiSetupRelative;
constexpr std::size_t kProjFxDataOffset       = kProjDataOffset + kProjFxDataRelative;
constexpr std::size_t kProjFxTrapOffset       = kProjDataOffset + kProjFxTrapRelative;

// .sdir region: one MsmSdirEntry (0x20) + sentinel (4) + one MsmAdpcmCoefs (0x28).
constexpr std::size_t kSdirRegionOffset = kGroupBankFileOffset + kSdirOffsetValue;

constexpr std::size_t kSampleIdOffset          = kSdirRegionOffset + 0x00;
constexpr std::size_t kReferenceCountOffset    = kSdirRegionOffset + 0x02;
constexpr std::size_t kSampleOffsetFieldOffset = kSdirRegionOffset + 0x04;
constexpr std::uint32_t kSampleDataRelativeOffset = 2;
constexpr std::uint16_t kSdirSentinelReferenceCount = 0x2468;
constexpr std::size_t kRuntimeAddressOffset    = kSdirRegionOffset + 0x08;
constexpr std::size_t kInfoOffset              = kSdirRegionOffset + 0x0C;
constexpr std::size_t kNumSamplesAndFmtOffset  = kSdirRegionOffset + 0x10;
constexpr std::size_t kLoopStartSampleOffset   = kSdirRegionOffset + 0x14;
constexpr std::size_t kLoopLengthSamplesOffset = kSdirRegionOffset + 0x18;
constexpr std::size_t kAdpcmParmOffsetOffset   = kSdirRegionOffset + 0x1C;

constexpr std::size_t kSentinelOffset = kSdirRegionOffset + 0x20; // id 0xFFFF + typed reference count

constexpr std::uint32_t kAdpcmParmOffsetValue = 0x24; // relative to kSdirRegionOffset
constexpr std::size_t kCoefsOffset = kSdirRegionOffset + kAdpcmParmOffsetValue;

constexpr std::size_t kBytesPerFrameOffset = kCoefsOffset + 0x00;
constexpr std::size_t kPsOffset            = kCoefsOffset + 0x02;
constexpr std::size_t kLoopPsOffset        = kCoefsOffset + 0x03;
constexpr std::size_t kHist2Offset         = kCoefsOffset + 0x04;
constexpr std::size_t kHist1Offset         = kCoefsOffset + 0x06;
constexpr std::size_t kCoefArrayOffset     = kCoefsOffset + 0x08; // 16 * int16
constexpr std::size_t kCoefArrayCount      = 16;

constexpr std::size_t kGroupSngOffset = kGroupBankFileOffset + kSngBaseOffsetValue;
constexpr std::size_t kGroupSampleFileOffset = kChunk6Offset + kGroupSampleOffset;

constexpr std::uint32_t kPcmFormat           = 0x02;
constexpr std::uint32_t kPcmSampleCount      = 2;
constexpr std::uint32_t kPcmNumSamplesAndFmt = (kPcmFormat << 24) | kPcmSampleCount; // 0x02000002
constexpr std::size_t kPcmDataFileOffset     = kGroupSampleFileOffset + kSampleDataRelativeOffset;

constexpr std::size_t kArrInfoOffset              = 0x10;
constexpr std::size_t kArrLoopPointsOffset        = 0x14;
constexpr std::size_t kArrLoopPointCount          = 16;
constexpr std::size_t kArrTrackTableOffset        = 0x58;
constexpr std::size_t kArrTrackCount              = 64;
constexpr std::size_t kArrTrackOffset             = 0x158;
constexpr std::size_t kArrTrackEntrySize          = 0xC;
constexpr std::size_t kArrMasterTrackOffset       = 0x17C;
constexpr std::size_t kArrMasterTrackEntrySize    = 8;
constexpr std::size_t kArrPatternTableOffset      = 0x194;
constexpr std::size_t kArrPatternIndex            = 65;
constexpr std::size_t kArrPatternOffset           = 0x29C;
constexpr std::size_t kArrPatternHeaderSize       = 0xC;
constexpr std::size_t kArrTrackMidiTableOffset    = 0x2BA;
constexpr std::size_t kArrTrackSectionTableOffset = 0x2FA;
constexpr std::size_t kArrPitchBendStreamOffset   = 0x33A;
constexpr std::size_t kArrModulationStreamOffset  = 0x33E;
constexpr std::size_t kArrStreamSize              = 4;

class BeBuilder
{
public:
    void U8(std::uint8_t v) { bytes_.push_back(v); }

    void I8(std::int8_t v) { U8(static_cast<std::uint8_t>(v)); }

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

void WriteArr(BeBuilder& builder, std::size_t offset, std::uint32_t info, std::uint32_t loopBase)
{
    builder.ExpectAt(offset);
    builder.U32(kArrTrackTableOffset); // tTab
    builder.U32(kArrPatternTableOffset); // pTab
    builder.U32(kArrTrackMidiTableOffset); // tmTab
    builder.U32(kArrMasterTrackOffset); // mTrack
    builder.U32(info);
    for (std::size_t i = 0; i < kArrLoopPointCount; ++i)
    {
        builder.U32(loopBase + static_cast<std::uint32_t>(i));
    }
    builder.U32(kArrTrackSectionTableOffset); // tsTab

    builder.ExpectAt(offset + kArrTrackTableOffset);
    builder.U32(kArrTrackOffset);
    for (std::size_t i = 1; i < kArrTrackCount; ++i)
    {
        builder.U32(0);
    }

    builder.ExpectAt(offset + kArrTrackOffset);
    builder.U32(0x01020304); // time
    builder.Bytes({0x11, 0x22, 0x33, 0x44}); // program, velocity, reserved
    builder.U16(kArrPatternIndex);
    builder.Bytes({0x77, 0x88}); // transpose, velocity adjustment
    builder.U32(0xA1A2A3A4); // loop time
    builder.Bytes({0x91, 0x92, 0x93, 0x94});
    builder.U16(0xFFFE); // loop entry
    builder.U16(0x1234); // loop target
    builder.Fill(12, 0xB1); // opaque tail up to kArrMasterTrackOffset

    builder.ExpectAt(offset + kArrMasterTrackOffset);
    builder.U32(0x10203040);
    builder.U32(0x50607080);
    builder.U32(0x11223344);
    builder.U32(0x55667788);
    builder.U32(0xFFFFFFFF); // end of master track
    builder.U32(0x99AABBCC);

    builder.ExpectAt(offset + kArrPatternTableOffset);
    for (std::size_t i = 0; i < kArrPatternIndex; ++i)
    {
        builder.U32(0);
    }
    builder.U32(kArrPatternOffset);

    builder.ExpectAt(offset + kArrPatternOffset);
    builder.U32(0x01020304); // header length
    builder.U32(kArrPitchBendStreamOffset);
    builder.U32(kArrModulationStreamOffset);
    builder.U16(0x1122); // normal note time
    builder.Bytes({0x33, 0x44}); // key, velocity
    builder.U16(0x5566); // note length
    builder.U16(0x7788); // compact event time
    builder.Bytes({0x91, 0x02}); // compact command
    builder.U16(0x99AA); // empty event time
    builder.Bytes({0x00, 0x00});
    builder.U16(0xBBCC); // terminator time
    builder.Bytes({0xFF, 0xFF});

    builder.ExpectAt(offset + kArrTrackMidiTableOffset);
    for (std::size_t i = 0; i < kArrTrackCount; ++i)
    {
        builder.U8(static_cast<std::uint8_t>((i * 5 + 3) % 16));
    }

    builder.ExpectAt(offset + kArrTrackSectionTableOffset);
    for (std::size_t i = 0; i < kArrTrackCount; ++i)
    {
        builder.U8(static_cast<std::uint8_t>(i % 16));
    }

    builder.ExpectAt(offset + kArrPitchBendStreamOffset);
    builder.Bytes({0x02, 0x03, 0x80, 0x00});
    builder.ExpectAt(offset + kArrModulationStreamOffset);
    builder.Bytes({0x04, 0x05, 0x80, 0x00});
}

void WritePoolData(BeBuilder& builder)
{
    builder.ExpectAt(kPoolDataOffset);
    builder.U32(kPoolMacroRelative);
    builder.U32(kPoolCurveRelative);
    builder.U32(kPoolKeymapRelative);
    builder.U32(kPoolLayerRelative);

    builder.ExpectAt(kPoolMacroOffset);
    builder.U32(0x18); // nextOff
    builder.U16(0x1122);
    builder.Bytes({0xA1, 0xA2});
    builder.U32(0x01020301); // MSTEP para0, nonterminal opcode
    builder.U32(0x11121314); // MSTEP para1
    builder.U32(0x21222300); // MSTEP para0, terminal opcode
    builder.U32(0x31323334); // MSTEP para1
    builder.U32(0xFFFFFFFF); // end of macro MEM_DATA chain

    builder.ExpectAt(kPoolCurveOffset);
    builder.U32(0x10); // nextOff
    builder.U16(0x2233);
    builder.Bytes({0xB1, 0xB2});
    builder.Bytes({0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48});
    builder.U32(0xFFFFFFFF); // end of curve MEM_DATA chain

    builder.ExpectAt(kPoolKeymapOffset);
    builder.U32(0x10); // nextOff
    builder.U16(0x3344);
    builder.Bytes({0xC1, 0xC2});
    builder.U16(0x4455); // keymap entry id
    builder.Bytes({0xD1, 0xD2});
    builder.U16(0x6677); // priority offset
    builder.Bytes({0xD3, 0xD4});
    builder.U32(0xFFFFFFFF); // end of keymap MEM_DATA chain

    builder.ExpectAt(kPoolLayerOffset);
    builder.U32(0x18); // nextOff
    builder.U16(0x5566);
    builder.Bytes({0xE1, 0xE2});
    builder.U32(1);      // layer entry count
    builder.U16(0x7788); // layer entry id
    builder.Bytes({0x11, 0x12, 0x13, 0x14});
    builder.U16(0x99AA); // priority offset
    builder.Bytes({0x15, 0x16, 0x17, 0x18});
    builder.U32(0xFFFFFFFF); // end of layer MEM_DATA chain
}

void WriteProjectData(BeBuilder& builder)
{
    builder.ExpectAt(kProjFirstNodeOffset);
    builder.U32(kProjSecondNodeRelative); // project-relative nextOff
    builder.U16(0x1122);                  // id
    builder.U16(0);                       // song group
    builder.U32(kProjMacroListRelative);
    builder.U32(kProjSampleListRelative);
    builder.U32(kProjCurveListRelative);
    builder.U32(kProjKeymapListRelative);
    builder.U32(kProjLayerListRelative);
    builder.U32(kProjNormalPageRelative);
    builder.U32(kProjDrumPageRelative);
    builder.U32(kProjMidiSetupRelative);

    builder.ExpectAt(kProjSecondNodeOffset);
    builder.U32(kProjSentinelRelative); // project-relative nextOff
    builder.U16(0x3344);     // id
    builder.U16(1);          // FX group
    for (std::size_t i = 0; i < 5; ++i)
    {
        builder.U32(0); // macro/sample/curve/keymap/layer lists
    }
    builder.U32(kProjFxDataRelative); // project-relative FX_DATA table
    builder.Bytes({0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8});

    builder.ExpectAt(kProjSentinelOffset);
    builder.U32(0xFFFFFFFF); // end of GROUP_DATA chain

    builder.ExpectAt(kProjMacroListOffset);
    builder.U16(0x1234);
    builder.U16(0xFFFF);
    builder.ExpectAt(kProjSampleListOffset);
    builder.U16(0x8123); // inclusive-range marker and start
    builder.U16(0x4567); // inclusive-range end
    builder.U16(0xFFFF);
    builder.ExpectAt(kProjCurveListOffset);
    builder.U16(0x2345);
    builder.U16(0xFFFF);
    builder.ExpectAt(kProjKeymapListOffset);
    builder.U16(0x3456);
    builder.U16(0xFFFF);
    builder.ExpectAt(kProjLayerListOffset);
    builder.U16(0x8567); // inclusive-range marker and start
    builder.U16(0x6789); // inclusive-range end
    builder.U16(0xFFFF);

    builder.Fill(kProjNormalPageRelative - (kProjLayerListRelative + 6), 0xA0);
    builder.ExpectAt(kProjNormalPageOffset);
    builder.U16(0x1122);
    builder.Bytes({0x21, 0x22, 0x05, 0x23});
    builder.U16(0x3344); // terminator macro remains untouched
    builder.Bytes({0x31, 0x32, 0xFF, 0x33});

    builder.Fill(kProjDrumPageRelative - (kProjNormalPageRelative + 0x0C), 0xB0);
    builder.ExpectAt(kProjDrumPageOffset);
    builder.U16(0x5566);
    builder.Bytes({0x41, 0x42, 0x07, 0x43});
    builder.U16(0x7788); // terminator macro remains untouched
    builder.Bytes({0x51, 0x52, 0xFF, 0x53});

    builder.Fill(kProjMidiSetupRelative - (kProjDrumPageRelative + 0x0C), 0xC0);
    builder.ExpectAt(kProjMidiSetupOffset);
    builder.U16(0x99AA); // song id
    builder.Bytes({0xA3, 0xB4}); // reserved
    builder.Fill(0x50, 0x20); // byte-sized channel setup fields
    builder.U16(0xFFFF);      // end of MIDI setup list
    builder.Bytes({0xD1, 0xD2});

    builder.Fill(kProjFxDataRelative - (kProjMidiSetupRelative + 0x58), 0xD8);
    builder.ExpectAt(kProjFxDataOffset);
    builder.U16(1);                         // number of FX_TAB entries
    builder.Bytes({0xA1, 0xB2});            // reserved
    builder.U16(0x1234);                    // FX id
    builder.U16(0x5678);                    // macro id
    builder.Bytes({0x91, 0x92, 0x93, 0x94, 0x95, 0x96});

    builder.Fill(kProjFxTrapRelative - (kProjFxDataRelative + kProjFxDataSize), 0xB0);
    builder.ExpectAt(kProjFxTrapOffset);
    builder.U16(1);                         // resembles FX_DATA at node + tableOff
    builder.Bytes({0xC1, 0xD2});            // reserved
    builder.U16(0x1357);                    // trap id
    builder.U16(0x2468);                    // trap macro
    builder.Bytes({0x31, 0x32, 0x33, 0x34, 0x35, 0x36});
    builder.Fill(kProjDataSize - (kProjFxTrapRelative + kProjFxDataSize), 0xE8);
}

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

    // Chunk 1: MSM_AUXPARAM (ReverbHi and ReverbStd)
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

    b.ExpectAt(kAuxStdTypeOffset);
    b.U8(0x01); // type: ReverbStd
    b.ExpectAt(kAuxStdPadOffset);
    b.Bytes({0xA0, 0xA1, 0xA2}); // pad, preserved verbatim
    b.ExpectAt(kAuxStdTempDisableFXOffset);
    b.U32(0x10203040); // tempDisableFX
    b.ExpectAt(kAuxStdColorationOffset);
    b.F32(0.125f); // coloration
    b.F32(0.375f); // mix
    b.F32(1.5f);   // time
    b.F32(0.625f); // damping
    b.F32(0.2f);   // preDelay
    b.F32(3.0f);   // crosstalk
    b.ExpectAt(kAuxStdUnionTailOffset);
    b.Fill(kAuxUnionTailSize, 0xA8); // unused union tail, preserved verbatim
    b.ExpectAt(kChunk2Offset);

    // Chunk 2: group directory (1 entry)
    b.ExpectAt(kGroupIdOffset);
    b.U16(0x1234); // groupId
    b.U8(0);        // stackNo (0 is a valid stack index, not "no data")
    b.U8(5);        // subGrpId
    b.ExpectAt(kBankOffsetOffset);
    b.U32(kGroupBankOffset);   // bankOffset, relative to chunk 5
    b.U32(kGroupBankSize);     // bankSize
    b.U32(kGroupSampleOffset); // sampDataOffset, relative to chunk 6
    b.U32(kGroupSampleSize);   // sampDataSize
    b.ExpectAt(kGroupPaddingOffset);
    b.Fill(kGroupPaddingSize, 0x50); // preserved verbatim, not reverse engineered
    b.ExpectAt(kChunk3Offset);

    // Chunk 3: one group-resident song and one dummy song with the same sound group ID.
    b.ExpectAt(kSoundGroupIdOffset);
    b.U16(0x1234);        // soundGroupId
    b.U16(0x5678);        // songId
    b.U32(kGroupSongOffset); // songOffset, relative to this group's SNG base
    b.U32(kSongArrSize);     // songSize
    b.ExpectAt(kSeqSongGroupOffset);
    b.I8(0);    // songGroup
    b.I8(0x70); // volume
    b.Bytes({0x22, 0x23}); // padding

    b.ExpectAt(kDummySeqOffset);
    b.U16(0x1234);       // same soundGroupId; routing must use songGroup
    b.U16(0x9ABC);       // songId
    b.U32(kDummySongOffset); // songOffset, relative to chunk 7
    b.U32(kSongArrSize);     // songSize
    b.I8(-1);   // songGroup
    b.I8(0x60); // volume
    b.Bytes({0x32, 0x33}); // padding
    b.ExpectAt(kChunk4Offset);

    // Chunk 4: MSM_SE
    b.U16(0x1122); // gid
    b.U16(0x3344); // fxId
    b.U8(0x55);    // vol
    b.U8(0x66);    // pan
    b.I16(0x7788); // pitchBend
    b.U8(0x99);    // span
    b.U8(0xAA);    // reverb
    b.U8(0xBB);    // chorus
    b.U8(0xCC);    // emitterF
    b.U8(0xDD);    // emiComp
    b.Bytes({0xE1, 0xE2, 0xE3}); // padding
    b.ExpectAt(kChunk5Offset);

    // Chunk 5: this group's bank data
    b.Bytes({0x81, 0x82, 0x83, 0x84});
    b.ExpectAt(kPoolOffsetFieldOffset);
    b.U32(kPoolOffsetValue);    // poolOffset, relative to this header
    b.U32(kProjOffsetValue);    // projOffset
    b.U32(kSdirOffsetValue);    // sdirOffset
    b.U32(kSngBaseOffsetValue); // sngBaseOffset

    WritePoolData(b);
    WriteProjectData(b);

    b.ExpectAt(kSampleIdOffset);
    b.U16(0x0001); // sampleId
    b.U16(0x1357); // referenceCount
    b.ExpectAt(kSampleOffsetFieldOffset);
    b.U32(kSampleDataRelativeOffset); // sampleOffset, relative to this group's sample data
    b.U32(0x2468ACE0); // synthetic runtimeAddress value exercises the u32 conversion
    b.ExpectAt(kInfoOffset);
    b.U32(0x3C007D00); // pitch 60, sample rate 32000
    b.ExpectAt(kNumSamplesAndFmtOffset);
    b.U32(kPcmNumSamplesAndFmt); // format 2 PCM, 2 samples (4 bytes)
    b.ExpectAt(kLoopStartSampleOffset);
    b.U32(0x00000010);
    b.ExpectAt(kLoopLengthSamplesOffset);
    b.U32(0x00000020);
    b.ExpectAt(kAdpcmParmOffsetOffset);
    b.U32(0); // PCM has no ADPCM coefficient table

    b.ExpectAt(kSentinelOffset);
    b.U16(0xFFFF);
    b.U16(kSdirSentinelReferenceCount);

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

    b.ExpectAt(kGroupSngOffset);
    b.Bytes({0x91, 0x92, 0x93, 0x94});
    WriteArr(b, kGroupSngOffset + kGroupSongOffset, 0x11223344, 0x10000000);
    b.ExpectAt(kChunk6Offset);

    // Chunk 6: this group's sample data, raw
    b.Bytes({0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68});
    b.ExpectAt(kGroupSampleFileOffset);
    // 2-byte lead-in plus 2 PCM int16 samples in big-endian wire order.
    b.Bytes({0x40, 0x41, 0x12, 0x34, 0x56, 0x78});
    b.ExpectAt(kChunk7Offset);

    // Chunk 7: dummy music ARR
    b.Bytes({0xD1, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8});
    WriteArr(b, kChunk7Offset + kDummySongOffset, 0xA1B2C3D4, 0x20000000);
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

std::uint16_t ReadU16At(const std::vector<std::uint8_t>& data, std::size_t offset, bool isBigEndian)
{
    assert(offset + 1 < data.size());
    if (isBigEndian)
    {
        return static_cast<std::uint16_t>(
            (static_cast<std::uint16_t>(data[offset + 0]) << 8) | data[offset + 1]);
    }
    return static_cast<std::uint16_t>(data[offset + 0] | (static_cast<std::uint16_t>(data[offset + 1]) << 8));
}

std::uint32_t ReadU32At(const std::vector<std::uint8_t>& data, std::size_t offset, bool isBigEndian)
{
    assert(offset + 3 < data.size());
    if (isBigEndian)
    {
        return (static_cast<std::uint32_t>(data[offset + 0]) << 24) |
               (static_cast<std::uint32_t>(data[offset + 1]) << 16) |
               (static_cast<std::uint32_t>(data[offset + 2]) << 8) |
               static_cast<std::uint32_t>(data[offset + 3]);
    }
    return static_cast<std::uint32_t>(data[offset + 0]) |
           (static_cast<std::uint32_t>(data[offset + 1]) << 8) |
           (static_cast<std::uint32_t>(data[offset + 2]) << 16) |
           (static_cast<std::uint32_t>(data[offset + 3]) << 24);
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
    std::size_t size);

void AssertArrSwapped(
    const std::vector<std::uint8_t>& be,
    const std::vector<std::uint8_t>& le,
    std::size_t offset)
{
    for (std::size_t field = 0; field < 5; ++field)
    {
        Assert32Swapped(be, le, offset + field * 4);
    }
    for (std::size_t i = 0; i < kArrLoopPointCount; ++i)
    {
        Assert32Swapped(be, le, offset + kArrLoopPointsOffset + i * 4);
    }
    Assert32Swapped(be, le, offset + 0x54);

    Assert32Swapped(be, le, offset + kArrTrackTableOffset);
    for (std::size_t i = 1; i < kArrTrackCount; ++i)
    {
        Assert32Swapped(be, le, offset + kArrTrackTableOffset + i * 4);
    }

    Assert32Swapped(be, le, offset + kArrTrackOffset + 0x0);
    AssertBytesUnchanged(be, le, offset + kArrTrackOffset + 0x4, 4);
    Assert16Swapped(be, le, offset + kArrTrackOffset + 0x8);
    AssertBytesUnchanged(be, le, offset + kArrTrackOffset + 0xA, 2);
    Assert32Swapped(be, le, offset + kArrTrackOffset + kArrTrackEntrySize + 0x0);
    AssertBytesUnchanged(be, le, offset + kArrTrackOffset + kArrTrackEntrySize + 0x4, 4);
    Assert16Swapped(be, le, offset + kArrTrackOffset + kArrTrackEntrySize + 0x8);
    Assert16Swapped(be, le, offset + kArrTrackOffset + kArrTrackEntrySize + 0xA);
    AssertBytesUnchanged(be, le, offset + kArrTrackOffset + 2 * kArrTrackEntrySize, 12);

    for (std::size_t i = 0; i < 3; ++i)
    {
        const std::size_t entryOffset = offset + kArrMasterTrackOffset + i * kArrMasterTrackEntrySize;
        Assert32Swapped(be, le, entryOffset + 0x0);
        Assert32Swapped(be, le, entryOffset + 0x4);
    }

    for (std::size_t i = 0; i <= kArrPatternIndex; ++i)
    {
        Assert32Swapped(be, le, offset + kArrPatternTableOffset + i * 4);
    }
    for (std::size_t i = 0; i < 3; ++i)
    {
        Assert32Swapped(be, le, offset + kArrPatternOffset + i * 4);
    }

    const std::size_t normalNote = offset + kArrPatternOffset + kArrPatternHeaderSize;
    Assert16Swapped(be, le, normalNote + 0x0);
    AssertBytesUnchanged(be, le, normalNote + 0x2, 2);
    Assert16Swapped(be, le, normalNote + 0x4);
    const std::size_t compactEvent = normalNote + 6;
    Assert16Swapped(be, le, compactEvent + 0x0);
    AssertBytesUnchanged(be, le, compactEvent + 0x2, 2);
    const std::size_t emptyEvent = compactEvent + 4;
    Assert16Swapped(be, le, emptyEvent + 0x0);
    AssertBytesUnchanged(be, le, emptyEvent + 0x2, 2);
    const std::size_t terminator = emptyEvent + 4;
    Assert16Swapped(be, le, terminator + 0x0);
    AssertBytesUnchanged(be, le, terminator + 0x2, 2);

    AssertBytesUnchanged(be, le, offset + kArrTrackMidiTableOffset, kArrTrackCount);
    AssertBytesUnchanged(be, le, offset + kArrTrackSectionTableOffset, kArrTrackCount);
    AssertBytesUnchanged(be, le, offset + kArrPitchBendStreamOffset, kArrStreamSize);
    AssertBytesUnchanged(be, le, offset + kArrModulationStreamOffset, kArrStreamSize);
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

        switch (static_cast<gcesfa::formats::MsmAuxParamType>(xa.type))
        {
            case gcesfa::formats::MsmAuxParamType::ReverbHi:
                assert(xa.revHi.tempDisableFX == xb.revHi.tempDisableFX);
                assert(xa.revHi.coloration == xb.revHi.coloration);
                assert(xa.revHi.mix == xb.revHi.mix);
                assert(xa.revHi.time == xb.revHi.time);
                assert(xa.revHi.damping == xb.revHi.damping);
                assert(xa.revHi.preDelay == xb.revHi.preDelay);
                assert(xa.revHi.crosstalk == xb.revHi.crosstalk);
                break;
            case gcesfa::formats::MsmAuxParamType::ReverbStd:
                assert(xa.revStd.tempDisableFX == xb.revStd.tempDisableFX);
                assert(xa.revStd.coloration == xb.revStd.coloration);
                assert(xa.revStd.mix == xb.revStd.mix);
                assert(xa.revStd.time == xb.revStd.time);
                assert(xa.revStd.damping == xb.revStd.damping);
                assert(xa.revStd.preDelay == xb.revStd.preDelay);
                assert(xa.revStd.crosstalk == xb.revStd.crosstalk);
                break;
            case gcesfa::formats::MsmAuxParamType::Chorus:
                assert(xa.chorus.baseDelay == xb.chorus.baseDelay);
                assert(xa.chorus.variation == xb.chorus.variation);
                assert(xa.chorus.period == xb.chorus.period);
                break;
            case gcesfa::formats::MsmAuxParamType::Delay:
                assert(xa.delay.delay == xb.delay.delay);
                assert(xa.delay.feedback == xb.delay.feedback);
                assert(xa.delay.output == xb.delay.output);
                break;
            default:
                break;
        }
        assert(xa.unionTail == xb.unionTail);
    }
    // Chunks 5/6/7 typed ranges are kept in source byte order (EndianBlob), so
    // compare sizes only; byte-level and semantic checks happen elsewhere.
    assert(a.chunk5Backing.size() == b.chunk5Backing.size());
    assert(a.chunk6Backing.size() == b.chunk6Backing.size());
    assert(a.chunk7Raw.bytes.size() == b.chunk7Raw.bytes.size());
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
        assert(sa.soundGroupId == sb.soundGroupId);
        assert(sa.songId == sb.songId);
        assert(sa.songOffset == sb.songOffset);
        assert(sa.songSize == sb.songSize);
        assert(sa.songGroup == sb.songGroup);
        assert(sa.volume == sb.volume);
        assert(sa.padding == sb.padding);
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

        assert(grpA.poolData.bytes.size() == grpB.poolData.bytes.size());
        assert(grpA.projData.bytes.size() == grpB.projData.bytes.size());
        assert(grpA.sngData.bytes.size() == grpB.sngData.bytes.size());
        assert(grpA.sampData.bytes.size() == grpB.sampData.bytes.size());
        assert(grpA.sdirSentinelReferenceCount == grpB.sdirSentinelReferenceCount);

        assert(grpA.sdirSamples.size() == grpB.sdirSamples.size());
        for (std::size_t j = 0; j < grpA.sdirSamples.size(); ++j)
        {
            const auto& sampA = grpA.sdirSamples[j];
            const auto& sampB = grpB.sdirSamples[j];

            assert(sampA.entry.sampleId == sampB.entry.sampleId);
            assert(sampA.entry.referenceCount == sampB.entry.referenceCount);
            assert(sampA.entry.sampleOffset == sampB.entry.sampleOffset);
            assert(sampA.entry.runtimeAddress == sampB.entry.runtimeAddress);
            assert(sampA.entry.info == sampB.entry.info);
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

bool RemoveTestFiles(
    const std::filesystem::path& testFile,
    const std::filesystem::path& roundtripFile)
{
    std::error_code error;
    std::filesystem::remove(testFile, error);
    bool cleanupSucceeded = !error;
    error.clear();
    const bool testExists = std::filesystem::exists(testFile, error);
    cleanupSucceeded = cleanupSucceeded && !error && !testExists;
    error.clear();
    std::filesystem::remove(roundtripFile, error);
    cleanupSucceeded = cleanupSucceeded && !error;
    error.clear();
    const bool roundtripExists = std::filesystem::exists(roundtripFile, error);
    cleanupSucceeded = cleanupSucceeded && !error && !roundtripExists;
    error.clear();
    std::filesystem::remove(
        std::filesystem::temp_directory_path() / "esfa_msm_pcm_be_roundtrip.msm", error);
    return cleanupSucceeded && !error && !roundtripExists;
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

        assert(beMsm->auxParams.size() == 2);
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
        {
            const auto& aux = beMsm->auxParams[1];
            assert(static_cast<int>(aux.type) == 1);
            assert((aux.pad == std::array<std::uint8_t, 3>{0xA0, 0xA1, 0xA2}));
            assert(aux.revStd.tempDisableFX == 0x10203040);
            assert(aux.revStd.coloration == 0.125f);
            assert(aux.revStd.mix == 0.375f);
            assert(aux.revStd.time == 1.5f);
            assert(aux.revStd.damping == 0.625f);
            assert(aux.revStd.preDelay == 0.2f);
            assert(aux.revStd.crosstalk == 3.0f);
            {
                std::vector<std::uint8_t> expectedTail(kAuxUnionTailSize);
                for (std::size_t i = 0; i < expectedTail.size(); ++i)
                {
                    expectedTail[i] = static_cast<std::uint8_t>(0xA8 + i);
                }
                assert(aux.unionTail == expectedTail);
            }
        }
        assert((beMsm->chunk4Raw == std::vector<std::uint8_t>{
            0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
            0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xE1, 0xE2, 0xE3}));
        assert(beMsm->chunk7Raw.bytes.size() == kChunk7Size);
        assert((std::vector<std::uint8_t>(
                    beMsm->chunk7Raw.bytes.begin(), beMsm->chunk7Raw.bytes.begin() + kDummySongOffset) ==
                std::vector<std::uint8_t>{0xD1, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8}));
        assert(beMsm->chunk7Raw.bytes[kDummySongOffset + kArrInfoOffset + 0] == 0xA1);
        assert(beMsm->chunk7Raw.bytes[kDummySongOffset + kArrInfoOffset + 3] == 0xD4);
        assert((beMsm->chunk8Raw == std::vector<std::uint8_t>{0x99, 0xA0, 0xB0, 0xC0}));
        assert(beMsm->chunk5Backing.size() == kChunk5Size);
        assert((std::vector<std::uint8_t>(
                    beMsm->chunk5Backing.begin(), beMsm->chunk5Backing.begin() + kGroupBankOffset) ==
                std::vector<std::uint8_t>{0x81, 0x82, 0x83, 0x84}));
        assert(beMsm->chunk6Backing.size() == kChunk6Size);
        assert((std::vector<std::uint8_t>(
                    beMsm->chunk6Backing.begin(), beMsm->chunk6Backing.begin() + kGroupSampleOffset) ==
                std::vector<std::uint8_t>{0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68}));

        assert(beMsm->groupDirectory.size() == 1);
        {
            const auto& g = beMsm->groupDirectory[0];
            assert(g.groupId == 0x1234);
            assert(g.stackNo == 0);
            assert(g.subGrpId == 5);
            assert(g.bankOffset == kGroupBankOffset);
            assert(g.bankSize == kGroupBankSize);
            assert(g.sampDataOffset == kGroupSampleOffset);
            assert(g.sampDataSize == kGroupSampleSize);
        }

        assert(beMsm->sequenceDirectory.size() == 2);
        {
            const auto& s = beMsm->sequenceDirectory[0];
            assert(s.soundGroupId == 0x1234);
            assert(s.songId == 0x5678);
            assert(s.songOffset == kGroupSongOffset);
            assert(s.songSize == kSongArrSize);
            assert(s.songGroup == 0);
            assert(s.volume == 0x70);
            assert((s.padding == std::array<std::uint8_t, 2>{0x22, 0x23}));

            const auto& dummy = beMsm->sequenceDirectory[1];
            assert(dummy.soundGroupId == 0x1234);
            assert(dummy.songId == 0x9ABC);
            assert(dummy.songOffset == kDummySongOffset);
            assert(dummy.songSize == kSongArrSize);
            assert(dummy.songGroup == -1);
            assert(dummy.volume == 0x60);
            assert((dummy.padding == std::array<std::uint8_t, 2>{0x32, 0x33}));
        }

        assert(beMsm->groups.size() == 1);
        {
            const auto& grp = beMsm->groups[0];
            assert(grp.header.poolOffset == kPoolOffsetValue);
            assert(grp.header.projOffset == kProjOffsetValue);
            assert(grp.header.sdirOffset == kSdirOffsetValue);
            assert(grp.header.sngBaseOffset == kSngBaseOffsetValue);
            assert(grp.poolData.isBigEndian);
            assert(grp.poolData.bytes.size() == kPoolDataSize);
            assert(ReadU32At(grp.poolData.bytes, 0x00, true) == kPoolMacroRelative);
            assert(ReadU32At(grp.poolData.bytes, 0x04, true) == kPoolCurveRelative);
            assert(ReadU32At(grp.poolData.bytes, 0x08, true) == kPoolKeymapRelative);
            assert(ReadU32At(grp.poolData.bytes, 0x0C, true) == kPoolLayerRelative);
            assert(ReadU32At(grp.poolData.bytes, kPoolMacroRelative + 0x00, true) == 0x18);
            assert(ReadU16At(grp.poolData.bytes, kPoolMacroRelative + 0x04, true) == 0x1122);
            assert(ReadU32At(grp.poolData.bytes, kPoolMacroRelative + 0x08, true) == 0x01020301);
            assert(ReadU32At(grp.poolData.bytes, kPoolMacroRelative + 0x0C, true) == 0x11121314);
            assert(ReadU32At(grp.poolData.bytes, kPoolMacroRelative + 0x10, true) == 0x21222300);
            assert(ReadU32At(grp.poolData.bytes, kPoolMacroRelative + 0x14, true) == 0x31323334);
            assert(ReadU32At(grp.poolData.bytes, kPoolCurveRelative + 0x00, true) == 0x10);
            assert(ReadU16At(grp.poolData.bytes, kPoolCurveRelative + 0x04, true) == 0x2233);
            assert(ReadU32At(grp.poolData.bytes, kPoolKeymapRelative + 0x00, true) == 0x10);
            assert(ReadU16At(grp.poolData.bytes, kPoolKeymapRelative + 0x04, true) == 0x3344);
            assert(ReadU16At(grp.poolData.bytes, kPoolKeymapRelative + 0x08, true) == 0x4455);
            assert(ReadU16At(grp.poolData.bytes, kPoolKeymapRelative + 0x0C, true) == 0x6677);
            assert(ReadU32At(grp.poolData.bytes, kPoolLayerRelative + 0x00, true) == 0x18);
            assert(ReadU16At(grp.poolData.bytes, kPoolLayerRelative + 0x04, true) == 0x5566);
            assert(ReadU32At(grp.poolData.bytes, kPoolLayerRelative + 0x08, true) == 1);
            assert(ReadU16At(grp.poolData.bytes, kPoolLayerRelative + 0x0C, true) == 0x7788);
            assert(ReadU16At(grp.poolData.bytes, kPoolLayerRelative + 0x12, true) == 0x99AA);
            assert(grp.projData.isBigEndian);
            assert(grp.projData.bytes.size() == kProjDataSize);
            assert(ReadU32At(grp.projData.bytes, 0x00, true) == kProjSecondNodeRelative);
            assert(ReadU16At(grp.projData.bytes, 0x04, true) == 0x1122);
            assert(ReadU16At(grp.projData.bytes, 0x06, true) == 0);
            assert(ReadU32At(grp.projData.bytes, 0x08, true) == kProjMacroListRelative);
            assert(ReadU32At(grp.projData.bytes, 0x0C, true) == kProjSampleListRelative);
            assert(ReadU32At(grp.projData.bytes, 0x10, true) == kProjCurveListRelative);
            assert(ReadU32At(grp.projData.bytes, 0x14, true) == kProjKeymapListRelative);
            assert(ReadU32At(grp.projData.bytes, 0x18, true) == kProjLayerListRelative);
            assert(ReadU32At(grp.projData.bytes, 0x1C, true) == kProjNormalPageRelative);
            assert(ReadU32At(grp.projData.bytes, 0x20, true) == kProjDrumPageRelative);
            assert(ReadU32At(grp.projData.bytes, 0x24, true) == kProjMidiSetupRelative);
            assert(ReadU32At(grp.projData.bytes, kProjSecondNodeRelative + 0x00, true) == kProjSentinelRelative);
            assert(ReadU16At(grp.projData.bytes, kProjSecondNodeRelative + 0x04, true) == 0x3344);
            assert(ReadU16At(grp.projData.bytes, kProjSecondNodeRelative + 0x06, true) == 1);
            assert(ReadU32At(grp.projData.bytes, kProjSecondNodeRelative + 0x1C, true) == kProjFxDataRelative);
            assert(ReadU32At(grp.projData.bytes, kProjSentinelRelative, true) == 0xFFFFFFFF);
            assert(ReadU16At(grp.projData.bytes, kProjMacroListRelative + 0x00, true) == 0x1234);
            assert(ReadU16At(grp.projData.bytes, kProjSampleListRelative + 0x00, true) == 0x8123);
            assert(ReadU16At(grp.projData.bytes, kProjSampleListRelative + 0x02, true) == 0x4567);
            assert(ReadU16At(grp.projData.bytes, kProjCurveListRelative + 0x00, true) == 0x2345);
            assert(ReadU16At(grp.projData.bytes, kProjKeymapListRelative + 0x00, true) == 0x3456);
            assert(ReadU16At(grp.projData.bytes, kProjLayerListRelative + 0x00, true) == 0x8567);
            assert(ReadU16At(grp.projData.bytes, kProjLayerListRelative + 0x02, true) == 0x6789);
            assert(ReadU16At(grp.projData.bytes, kProjNormalPageRelative + 0x00, true) == 0x1122);
            assert(ReadU16At(grp.projData.bytes, kProjDrumPageRelative + 0x00, true) == 0x5566);
            assert(ReadU16At(grp.projData.bytes, kProjMidiSetupRelative + 0x00, true) == 0x99AA);
            assert(ReadU16At(grp.projData.bytes, kProjFxDataRelative + 0x00, true) == 1);
            assert(ReadU16At(grp.projData.bytes, kProjFxDataRelative + 0x04, true) == 0x1234);
            assert(ReadU16At(grp.projData.bytes, kProjFxDataRelative + 0x06, true) == 0x5678);
            assert(grp.sngData.isBigEndian);
            assert(grp.sngData.bytes.size() == kGroupSngSize);
            assert((std::vector<std::uint8_t>(
                        grp.sngData.bytes.begin(), grp.sngData.bytes.begin() + kGroupSongOffset) ==
                    std::vector<std::uint8_t>{0x91, 0x92, 0x93, 0x94}));
            assert(grp.sngData.bytes[kGroupSongOffset + kArrInfoOffset + 0] == 0x11);
            assert(grp.sngData.bytes[kGroupSongOffset + kArrInfoOffset + 3] == 0x44);
            assert(grp.sampData.isBigEndian);
            assert((grp.sampData.bytes ==
                    std::vector<std::uint8_t>{0x40, 0x41, 0x12, 0x34, 0x56, 0x78}));
            assert(ReadU16At(grp.sampData.bytes, kSampleDataRelativeOffset + 0, true) == 0x1234);
            assert(ReadU16At(grp.sampData.bytes, kSampleDataRelativeOffset + 2, true) == 0x5678);

            assert(grp.sdirSamples.size() == 1);
            const auto& samp = grp.sdirSamples[0];
            assert(samp.entry.sampleId == 1);
            assert(samp.entry.referenceCount == 0x1357);
            assert(samp.entry.sampleOffset == kSampleDataRelativeOffset);
            assert(samp.entry.runtimeAddress == 0x2468ACE0);
            assert(samp.entry.info == 0x3C007D00);
            assert(samp.entry.numSamplesAndFmt == kPcmNumSamplesAndFmt);
            assert(samp.entry.adpcmParmOffset == 0);
            assert(grp.sdirSentinelReferenceCount == kSdirSentinelReferenceCount);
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

        // Chunk 1: MSM_AUXPARAM. Types and padding are byte-sized; the
        // ReverbHi and ReverbStd fields are u32/f32 and all swap.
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
        assert(leBytes[kAuxStdTypeOffset] == beBytes[kAuxStdTypeOffset]);
        AssertBytesUnchanged(beBytes, leBytes, kAuxStdPadOffset, kAuxPadSize);
        Assert32Swapped(beBytes, leBytes, kAuxStdTempDisableFXOffset);
        Assert32Swapped(beBytes, leBytes, kAuxStdColorationOffset);
        Assert32Swapped(beBytes, leBytes, kAuxStdMixOffset);
        Assert32Swapped(beBytes, leBytes, kAuxStdTimeOffset);
        Assert32Swapped(beBytes, leBytes, kAuxStdDampingOffset);
        Assert32Swapped(beBytes, leBytes, kAuxStdPreDelayOffset);
        Assert32Swapped(beBytes, leBytes, kAuxStdCrosstalkOffset);
        AssertBytesUnchanged(beBytes, leBytes, kAuxStdUnionTailOffset, kAuxUnionTailSize);

        // Chunk 4: MSM_SE swaps only gid, fxId, and pitchBend.
        Assert16Swapped(beBytes, leBytes, kSeGroupIdOffset);
        Assert16Swapped(beBytes, leBytes, kSeEffectIdOffset);
        assert(leBytes[kSeVolumeOffset] == beBytes[kSeVolumeOffset]);
        assert(leBytes[kSePanOffset] == beBytes[kSePanOffset]);
        Assert16Swapped(beBytes, leBytes, kSePitchBendOffset);
        assert(leBytes[kSeSpanOffset] == beBytes[kSeSpanOffset]);
        assert(leBytes[kSeReverbOffset] == beBytes[kSeReverbOffset]);
        assert(leBytes[kSeChorusOffset] == beBytes[kSeChorusOffset]);
        assert(leBytes[kSeEmitterOffset] == beBytes[kSeEmitterOffset]);
        assert(leBytes[kSeComponentOffset] == beBytes[kSeComponentOffset]);
        AssertBytesUnchanged(beBytes, leBytes, kSePaddingOffset, kSePaddingSize);

        // Chunk 7 contains the dummy-song ARR selected by songGroup == -1.
        AssertBytesUnchanged(beBytes, leBytes, kChunk7Offset, kDummySongOffset);
        AssertArrSwapped(beBytes, leBytes, kChunk7Offset + kDummySongOffset);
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
        Assert16Swapped(beBytes, leBytes, kSoundGroupIdOffset);
        Assert16Swapped(beBytes, leBytes, kSeqSongIdOffset);
        Assert32Swapped(beBytes, leBytes, kSongOffsetFieldOffset);
        Assert32Swapped(beBytes, leBytes, kSongSizeFieldOffset);
        assert(leBytes[kSeqSongGroupOffset] == beBytes[kSeqSongGroupOffset]);
        assert(leBytes[kSeqVolumeOffset] == beBytes[kSeqVolumeOffset]);
        AssertBytesUnchanged(beBytes, leBytes, kSeqPaddingOffset, kSeqPaddingSize);
        Assert16Swapped(beBytes, leBytes, kDummySeqOffset + 0x00);
        Assert16Swapped(beBytes, leBytes, kDummySeqOffset + 0x02);
        Assert32Swapped(beBytes, leBytes, kDummySeqOffset + 0x04);
        Assert32Swapped(beBytes, leBytes, kDummySeqOffset + 0x08);
        assert(leBytes[kDummySeqOffset + 0x0C] == beBytes[kDummySeqOffset + 0x0C]);
        assert(leBytes[kDummySeqOffset + 0x0D] == beBytes[kDummySeqOffset + 0x0D]);
        AssertBytesUnchanged(beBytes, leBytes, kDummySeqOffset + 0x0E, 2);

        // Chunk 5: group header
        AssertBytesUnchanged(beBytes, leBytes, kChunk5Offset, kGroupBankOffset);
        Assert32Swapped(beBytes, leBytes, kPoolOffsetFieldOffset);
        Assert32Swapped(beBytes, leBytes, kProjOffsetFieldOffset);
        Assert32Swapped(beBytes, leBytes, kSdirOffsetFieldOffset);
        Assert32Swapped(beBytes, leBytes, kSngBaseOffsetFieldOffset);

        // POOL_DATA header and each typed MEM_DATA chain.
        Assert32Swapped(beBytes, leBytes, kPoolDataOffset + 0x00);
        Assert32Swapped(beBytes, leBytes, kPoolDataOffset + 0x04);
        Assert32Swapped(beBytes, leBytes, kPoolDataOffset + 0x08);
        Assert32Swapped(beBytes, leBytes, kPoolDataOffset + 0x0C);

        Assert32Swapped(beBytes, leBytes, kPoolMacroOffset + 0x00);
        Assert16Swapped(beBytes, leBytes, kPoolMacroOffset + 0x04);
        AssertBytesUnchanged(beBytes, leBytes, kPoolMacroOffset + 0x06, 2);
        Assert32Swapped(beBytes, leBytes, kPoolMacroOffset + 0x08);
        Assert32Swapped(beBytes, leBytes, kPoolMacroOffset + 0x0C);
        Assert32Swapped(beBytes, leBytes, kPoolMacroOffset + 0x10);
        Assert32Swapped(beBytes, leBytes, kPoolMacroOffset + 0x14);
        AssertBytesUnchanged(beBytes, leBytes, kPoolMacroOffset + 0x18, 4);

        Assert32Swapped(beBytes, leBytes, kPoolCurveOffset + 0x00);
        Assert16Swapped(beBytes, leBytes, kPoolCurveOffset + 0x04);
        AssertBytesUnchanged(beBytes, leBytes, kPoolCurveOffset + 0x06, 10);
        AssertBytesUnchanged(beBytes, leBytes, kPoolCurveOffset + 0x10, 4);

        Assert32Swapped(beBytes, leBytes, kPoolKeymapOffset + 0x00);
        Assert16Swapped(beBytes, leBytes, kPoolKeymapOffset + 0x04);
        AssertBytesUnchanged(beBytes, leBytes, kPoolKeymapOffset + 0x06, 2);
        Assert16Swapped(beBytes, leBytes, kPoolKeymapOffset + 0x08);
        AssertBytesUnchanged(beBytes, leBytes, kPoolKeymapOffset + 0x0A, 2);
        Assert16Swapped(beBytes, leBytes, kPoolKeymapOffset + 0x0C);
        AssertBytesUnchanged(beBytes, leBytes, kPoolKeymapOffset + 0x0E, 2);
        AssertBytesUnchanged(beBytes, leBytes, kPoolKeymapOffset + 0x10, 4);

        Assert32Swapped(beBytes, leBytes, kPoolLayerOffset + 0x00);
        Assert16Swapped(beBytes, leBytes, kPoolLayerOffset + 0x04);
        AssertBytesUnchanged(beBytes, leBytes, kPoolLayerOffset + 0x06, 2);
        Assert32Swapped(beBytes, leBytes, kPoolLayerOffset + 0x08);
        Assert16Swapped(beBytes, leBytes, kPoolLayerOffset + 0x0C);
        AssertBytesUnchanged(beBytes, leBytes, kPoolLayerOffset + 0x0E, 4);
        Assert16Swapped(beBytes, leBytes, kPoolLayerOffset + 0x12);
        AssertBytesUnchanged(beBytes, leBytes, kPoolLayerOffset + 0x14, 4);
        AssertBytesUnchanged(beBytes, leBytes, kPoolLayerOffset + 0x18, 4);

        // Project GROUP_DATA chain and its project-relative FX_DATA table.
        Assert32Swapped(beBytes, leBytes, kProjFirstNodeOffset + 0x00);
        Assert16Swapped(beBytes, leBytes, kProjFirstNodeOffset + 0x04);
        Assert32Swapped(beBytes, leBytes, kProjFirstNodeOffset + 0x08);
        Assert32Swapped(beBytes, leBytes, kProjFirstNodeOffset + 0x0C);
        Assert32Swapped(beBytes, leBytes, kProjFirstNodeOffset + 0x10);
        Assert32Swapped(beBytes, leBytes, kProjFirstNodeOffset + 0x14);
        Assert32Swapped(beBytes, leBytes, kProjFirstNodeOffset + 0x18);
        Assert32Swapped(beBytes, leBytes, kProjFirstNodeOffset + 0x1C);
        Assert32Swapped(beBytes, leBytes, kProjFirstNodeOffset + 0x20);
        Assert32Swapped(beBytes, leBytes, kProjFirstNodeOffset + 0x24);
        Assert32Swapped(beBytes, leBytes, kProjSecondNodeOffset + 0x00);
        Assert16Swapped(beBytes, leBytes, kProjSecondNodeOffset + 0x04);
        Assert16Swapped(beBytes, leBytes, kProjSecondNodeOffset + 0x06);
        Assert32Swapped(beBytes, leBytes, kProjSecondNodeOffset + 0x1C);
        AssertBytesUnchanged(beBytes, leBytes, kProjSecondNodeOffset + 0x20, 8);
        AssertBytesUnchanged(beBytes, leBytes, kProjSentinelOffset, 4);

        Assert16Swapped(beBytes, leBytes, kProjMacroListOffset + 0x00);
        AssertBytesUnchanged(beBytes, leBytes, kProjMacroListOffset + 0x02, 2);
        Assert16Swapped(beBytes, leBytes, kProjSampleListOffset + 0x00);
        Assert16Swapped(beBytes, leBytes, kProjSampleListOffset + 0x02);
        AssertBytesUnchanged(beBytes, leBytes, kProjSampleListOffset + 0x04, 2);
        Assert16Swapped(beBytes, leBytes, kProjCurveListOffset + 0x00);
        AssertBytesUnchanged(beBytes, leBytes, kProjCurveListOffset + 0x02, 2);
        Assert16Swapped(beBytes, leBytes, kProjKeymapListOffset + 0x00);
        AssertBytesUnchanged(beBytes, leBytes, kProjKeymapListOffset + 0x02, 2);
        Assert16Swapped(beBytes, leBytes, kProjLayerListOffset + 0x00);
        Assert16Swapped(beBytes, leBytes, kProjLayerListOffset + 0x02);
        AssertBytesUnchanged(beBytes, leBytes, kProjLayerListOffset + 0x04, 2);
        AssertBytesUnchanged(
            beBytes,
            leBytes,
            kProjLayerListOffset + 0x06,
            kProjNormalPageRelative - (kProjLayerListRelative + 6));

        Assert16Swapped(beBytes, leBytes, kProjNormalPageOffset + 0x00);
        AssertBytesUnchanged(beBytes, leBytes, kProjNormalPageOffset + 0x02, 4);
        AssertBytesUnchanged(beBytes, leBytes, kProjNormalPageOffset + 0x06, 6);
        AssertBytesUnchanged(beBytes, leBytes, kProjNormalPageOffset + 0x0C, 4);
        Assert16Swapped(beBytes, leBytes, kProjDrumPageOffset + 0x00);
        AssertBytesUnchanged(beBytes, leBytes, kProjDrumPageOffset + 0x02, 4);
        AssertBytesUnchanged(beBytes, leBytes, kProjDrumPageOffset + 0x06, 6);
        AssertBytesUnchanged(beBytes, leBytes, kProjDrumPageOffset + 0x0C, 4);

        Assert16Swapped(beBytes, leBytes, kProjMidiSetupOffset + 0x00);
        AssertBytesUnchanged(beBytes, leBytes, kProjMidiSetupOffset + 0x02, 2);
        AssertBytesUnchanged(beBytes, leBytes, kProjMidiSetupOffset + 0x04, 0x50);
        AssertBytesUnchanged(beBytes, leBytes, kProjMidiSetupOffset + 0x54, 4);
        AssertBytesUnchanged(
            beBytes,
            leBytes,
            kProjMidiSetupOffset + 0x58,
            kProjFxDataRelative - (kProjMidiSetupRelative + 0x58));

        Assert16Swapped(beBytes, leBytes, kProjFxDataOffset + 0x00);
        AssertBytesUnchanged(beBytes, leBytes, kProjFxDataOffset + 0x02, 2);
        Assert16Swapped(beBytes, leBytes, kProjFxDataOffset + 0x04);
        Assert16Swapped(beBytes, leBytes, kProjFxDataOffset + 0x06);
        AssertBytesUnchanged(beBytes, leBytes, kProjFxDataOffset + 0x08, 6);
        AssertBytesUnchanged(
            beBytes,
            leBytes,
            kProjFxDataOffset + kProjFxDataSize,
            kProjFxTrapRelative - (kProjFxDataRelative + kProjFxDataSize));

        // A node-relative lookup would mutate this FX-shaped decoy.
        AssertBytesUnchanged(
            beBytes,
            leBytes,
            kProjFxTrapOffset,
            kProjDataSize - kProjFxTrapRelative);

        // .sdir entry
        Assert16Swapped(beBytes, leBytes, kSampleIdOffset);
        Assert16Swapped(beBytes, leBytes, kReferenceCountOffset);
        Assert32Swapped(beBytes, leBytes, kSampleOffsetFieldOffset);
        Assert32Swapped(beBytes, leBytes, kRuntimeAddressOffset);
        Assert32Swapped(beBytes, leBytes, kInfoOffset);
        Assert32Swapped(beBytes, leBytes, kNumSamplesAndFmtOffset);
        Assert32Swapped(beBytes, leBytes, kLoopStartSampleOffset);
        Assert32Swapped(beBytes, leBytes, kLoopLengthSamplesOffset);
        Assert32Swapped(beBytes, leBytes, kAdpcmParmOffsetOffset);

        // The sample ID terminates the list; the second word remains typed data.
        assert(leBytes[kSentinelOffset + 0] == 0xFF);
        assert(leBytes[kSentinelOffset + 1] == 0xFF);
        Assert16Swapped(beBytes, leBytes, kSentinelOffset + 2);

        // Orphan ADPCM coefficient blob (adpcmParmOffset == 0) is not exported and stays verbatim.
        AssertBytesUnchanged(beBytes, leBytes, kCoefsOffset, 0x28);

        // Group SNG contains the ARR selected by songGroup == group index 0.
        AssertBytesUnchanged(beBytes, leBytes, kGroupSngOffset, kGroupSongOffset);
        AssertArrSwapped(beBytes, leBytes, kGroupSngOffset + kGroupSongOffset);

        // Chunk 6: chunk prefix and PCM lead-in are opaque; PCM payload swaps.
        AssertBytesUnchanged(beBytes, leBytes, kChunk6Offset, kGroupSampleOffset);
        AssertBytesUnchanged(beBytes, leBytes, kGroupSampleFileOffset, kSampleDataRelativeOffset);
        Assert16Swapped(beBytes, leBytes, kPcmDataFileOffset + 0);
        Assert16Swapped(beBytes, leBytes, kPcmDataFileOffset + 2);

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

        // PCM is stored in source byte order; decoded sample values must match.
        {
            const auto& beGrp = beMsm->groups[0];
            const auto& leGrp = leMsm->groups[0];
            assert(beGrp.sampData.isBigEndian);
            assert(!leGrp.sampData.isBigEndian);
            assert(ReadU16At(beGrp.sampData.bytes, kSampleDataRelativeOffset + 0, true) == 0x1234);
            assert(ReadU16At(beGrp.sampData.bytes, kSampleDataRelativeOffset + 2, true) == 0x5678);
            assert(ReadU16At(leGrp.sampData.bytes, kSampleDataRelativeOffset + 0, false) == 0x1234);
            assert(ReadU16At(leGrp.sampData.bytes, kSampleDataRelativeOffset + 2, false) == 0x5678);
        }

        // LE -> BE export must restore the original PCM wire bytes.
        const std::filesystem::path beRoundtripFile =
            std::filesystem::temp_directory_path() / "esfa_msm_pcm_be_roundtrip.msm";
        auto beOutStream = std::make_shared<esfa::stream::FileStream>(
            beRoundtripFile, esfa::stream::FileMode::Write);
        auto beOutBounded = std::make_shared<esfa::stream::BoundedStream>(
            beOutStream, 0, meta.size);
        esfa::binary::Writer beWriter(beOutBounded);
        beWriter.SetEndianness(esfa::bit::Endianness::Big);
        registry.Export("msm", beWriter, leMsm, ctx);
        beWriter.Close();

        const auto beRoundtripBytes = ReadFile(beRoundtripFile);
        assert(beRoundtripBytes.size() == kTotalFileSize);
        AssertBytesUnchanged(beBytes, beRoundtripBytes, kPcmDataFileOffset, kPcmSampleCount * 2);
        std::filesystem::remove(beRoundtripFile);

        fileStream->Close();
        outFileStream->Close();
        reparsedFileStream->Close();

        assert(RemoveTestFiles(testFile, roundtripFile));

        std::cout << "msm_gap_test: all assertions passed\n";
        return 0;
    }
    catch (...)
    {
        (void)RemoveTestFiles(testFile, roundtripFile);
        throw;
    }
}
