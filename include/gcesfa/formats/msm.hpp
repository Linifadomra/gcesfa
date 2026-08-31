#pragma once

/**
 * @file msm.hpp
 *
 * Data model for the .msm (Mario Party 4, 5, 6, 7 and DDR Mario Mix) audio container format.
 *
 * References:
 *  - https://github.com/Yoshimaster96/mpgc-sound-tools/wiki/MSM-File-Format
 *  - https://github.com/Yoshimaster96/mpgc-sound-tools
 *  - https://github.com/AxioDL/amuse
 *
 * All multi-byte integers in file streams are big-endian.
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// Chunk Descriptor (8 bytes). Interleaved offset and size pairs.
struct MsmChunkDesc
{
    uint32_t offset = 0; ///< Absolute file offset to chunk data in bytes
    uint32_t size   = 0; ///< Size of chunk data in bytes
};

// File Header (0x80 bytes).
struct MsmHeader
{
    std::array<char, 4> magic{'G', 'S', 'N', 'D'}; ///< Magic bytes "GSND"
    uint32_t version  = 2;                         ///< Format version (observed as 2)
    uint32_t fileSize = 0;                         ///< Total file size in bytes
    uint32_t reserved = 0;                         ///< Reserved, always 0
    std::array<MsmChunkDesc, 9> chunks{};          ///< Descriptors for chunks 0 through 8
    std::array<uint8_t, 40>     padding{};         ///< Padding to 0x80 bytes
};

// Chunk 0: MSM_INFO (0x40 bytes). System-wide audio configuration.
struct MsmInfo
{
    uint8_t  voices       = 0;  ///< Maximum simultaneous voices
    uint8_t  music        = 0;  ///< Maximum music channels
    uint8_t  sfx          = 0;  ///< Maximum sound effect channels
    uint8_t  grpMax       = 0;  ///< Maximum groups (typically 127)
    uint16_t musMax       = 0;  ///< Maximum music sequences
    uint16_t seMax        = 0;  ///< Maximum sound effects
    uint8_t  musChanMax   = 0;  ///< Maximum music sub-channels
    uint8_t  stackDepthA  = 0;  ///< Group stack A depth
    uint8_t  stackDepthB  = 0;  ///< Group stack B depth
    uint8_t  surroundF    = 0;  ///< Surround sound flag (0 for stereo, 1 for surround)
    std::array<uint8_t, 2> unkC{}; ///< Unknown parameters
    uint8_t  auxParamA    = 0;  ///< Auxiliary effect A parameter index
    uint8_t  auxParamB    = 0;  ///< Auxiliary effect B parameter index
    int32_t  minMem       = 0;  ///< Minimum memory buffer allocation in bytes
    int32_t  aramSize     = 0;  ///< Audio RAM buffer size in bytes
    int32_t  grpBufSizeA  = 0;  ///< Group buffer A size in bytes
    int32_t  grpBufSizeB  = 0;  ///< Group buffer B size in bytes
    int32_t  dummyMusSize = 0;  ///< Dummy music sequence buffer size in bytes
    int32_t  unk24        = 0;  ///< Unknown reserved buffer size
    uint8_t  baseGrpNum   = 0;  ///< Number of base group IDs
    std::array<int8_t, 23> baseGrp{}; ///< Base group ID list, unused slots are zero
};

// Chunk 1: MSM_AUXPARAM Reverb Standard parameters (28 bytes).
struct MsmAuxParamReverbStd
{
    uint32_t tempDisableFX = 0; ///< Temporary disable flag
    float    coloration    = 0; ///< Coloration filter parameter
    float    mix           = 0; ///< Wet/dry mix ratio
    float    time          = 0; ///< Reverb decay time in seconds
    float    damping       = 0; ///< High-frequency damping factor
    float    preDelay      = 0; ///< Pre-delay time in seconds
    float    crosstalk     = 0; ///< Channel crosstalk parameter
};

// Chunk 1: MSM_AUXPARAM Reverb High Quality parameters (28 bytes).
struct MsmAuxParamReverbHi
{
    uint32_t tempDisableFX = 0; ///< Temporary disable flag
    float    coloration    = 0; ///< Coloration filter parameter
    float    mix           = 0; ///< Wet/dry mix ratio
    float    time          = 0; ///< Reverb decay time in seconds
    float    damping       = 0; ///< High-frequency damping factor
    float    preDelay      = 0; ///< Pre-delay time in seconds
    float    crosstalk     = 0; ///< Channel crosstalk parameter
};

// Chunk 1: MSM_AUXPARAM Chorus parameters (12 bytes).
struct MsmAuxParamChorus
{
    uint32_t baseDelay = 0; ///< Base delay time in milliseconds
    uint32_t variation = 0; ///< Delay variation range in milliseconds
    uint32_t period    = 0; ///< Modulation period in milliseconds
};

// Chunk 1: MSM_AUXPARAM Delay parameters (36 bytes).
struct MsmAuxParamDelay
{
    std::array<uint32_t, 3> delay{};    ///< Per-channel delay times (left, right, surround)
    std::array<uint32_t, 3> feedback{}; ///< Per-channel feedback ratios
    std::array<uint32_t, 3> output{};   ///< Per-channel output gain levels
};

enum class MsmAuxParamType : int8_t
{
    ReverbHi = 0,
    ReverbStd = 1,
    Chorus = 2,
    Delay = 3,
};

// Chunk 1: MSM_AUXPARAM Entry (0x28 bytes).
struct MsmAuxParam
{
    static constexpr size_t kUnionSize = 0x24;

    int8_t type = 0;                  ///< Effect type (0 for ReverbStd, 1 for ReverbHi, 2 for Chorus, 3 for Delay)
    std::array<uint8_t, 3> pad{};      ///< Alignment padding

    MsmAuxParamReverbHi revHi{};       ///< High quality reverb parameters when type is 0
    MsmAuxParamReverbStd revStd{};     ///< Standard reverb parameters when type is 1
    MsmAuxParamChorus chorus{};        ///< Chorus parameters when type is 2
    MsmAuxParamDelay delay{};          ///< Delay parameters when type is 3

    std::vector<uint8_t> unionTail;    ///< Unused tail bytes of the 0x24 union region
};

// Chunk 2: Group Directory Entry (0x20 bytes per MSM_GRP_INFO entry).
struct MsmGroupDirEntry
{
    uint16_t groupId        = 0;  ///< Sound group identifier
    int8_t   stackNo        = 0;  ///< Group stack index (0 for stack A, 1 for stack B)
    int8_t   subGrpId       = 0;  ///< Sub-group identifier
    uint32_t bankOffset     = 0;  ///< Relative offset to group data in chunk 5
    uint32_t bankSize       = 0;  ///< Total size of group data in chunk 5 (0 if unused slot)
    uint32_t sampDataOffset = 0;  ///< Relative offset to sample audio data in chunk 6
    uint32_t sampDataSize   = 0;  ///< Total size of sample audio data in chunk 6
    std::array<uint8_t, 12> padding{}; ///< Unused padding bytes
};

// Chunk 3: Sequence Directory Entry (0x10 bytes per MSM_SONG_INFO entry).
struct MsmSequenceDirEntry
{
    uint16_t soundGroupId = 0; ///< Sound group identifier
    uint16_t songId       = 0; ///< Sequence song identifier
    uint32_t songOffset   = 0; ///< Relative byte offset in group SNG or chunk 7
    uint32_t songSize     = 0; ///< Size of sequence binary data in bytes
    int8_t   songGroup    = 0; ///< Group directory index, or negative for chunk 7
    int8_t   volume       = 0; ///< Master sequence volume
    std::array<uint8_t, 2> padding{}; ///< Unused alignment padding
};

// Chunk 4: MSM_SE Sound Effect Entry (0x10 bytes).
struct MsmSeEntry
{
    uint16_t gid       = 0; ///< Group identifier containing the sound effect
    uint16_t fxId      = 0; ///< Sound effect macro index or sample index
    uint8_t  vol       = 0; ///< Initial volume level (0 to 127)
    uint8_t  pan       = 0; ///< Initial stereo panning position (0 left, 64 center, 127 right)
    uint16_t pitchBend = 0; ///< Initial pitch bend offset (0x2000 for center/unaltered pitch)
    uint8_t  span      = 0; ///< Stereo span parameter
    uint8_t  reverb    = 0; ///< Reverb send level
    uint8_t  chorus    = 0; ///< Chorus send level
    uint8_t  emitterF  = 0; ///< 3D emitter flag
    uint8_t  component = 0; ///< Voice component index
    std::array<uint8_t, 3> padding{}; ///< Unused padding bytes
};

// Chunk 5: Group Bank Sub-header (0x10 bytes). Start of group bank data in chunk 5.
struct MsmGroupHeader
{
    uint32_t poolOffset    = 0; ///< Offset to POOL_DATA relative to group header start
    uint32_t projOffset    = 0; ///< Offset to PROJ_DATA relative to group header start
    uint32_t sdirOffset    = 0; ///< Offset to SDIR sample directory relative to group header start
    uint32_t sngBaseOffset = 0; ///< Offset to ARR_DATA sequence region relative to group header start
};

// Chunk 5: POOL_DATA Header (0x10 bytes). Root offsets to MusyX sound object chains.
struct MsmPoolData
{
    uint32_t macroOff  = 0; ///< Offset to macro chain relative to POOL_DATA start
    uint32_t curveOff  = 0; ///< Offset to volume/pitch curve chain relative to POOL_DATA start
    uint32_t keymapOff = 0; ///< Offset to keymap chain relative to POOL_DATA start
    uint32_t layerOff  = 0; ///< Offset to layer chain relative to POOL_DATA start
};

// Chunk 5: MEM_DATA Node Header (0x08 bytes). Linked-list node in POOL_DATA chains.
struct MsmMemData
{
    uint32_t nextOff  = 0; ///< Offset to next node (0xFFFFFFFF indicates end of list)
    uint16_t id       = 0; ///< Sound object identifier
    uint16_t reserved = 0; ///< Alignment padding field, always 0
};

// Chunk 5: Macro Step Command (0x08 bytes). Individual instruction in MusyX macro program.
struct MsmMacroStep
{
    uint32_t cmdPara0 = 0; ///< Opcode (bits 0-6) and first command parameter
    uint32_t cmdPara1 = 0; ///< Second command parameter or branch target offset
};

// Chunk 5: Keymap Entry (0x08 bytes). Maps MIDI key notes to macro or layer identifiers.
struct MsmKeymapEntry
{
    uint16_t id         = 0; ///< Target macro or layer sound identifier
    int8_t   transpose  = 0; ///< Key transposition offset in semitones (-128 to 127)
    uint8_t  panning    = 0; ///< Panning override (0 to 127, or 0x80 for default)
    int16_t  prioOffset = 0; ///< Voice allocation priority offset
    std::array<uint8_t, 2> reserved{}; ///< Reserved padding
};

// Chunk 5: Layer Entry (0x0C bytes). Defines simultaneous layered voice elements.
struct MsmLayerEntry
{
    uint16_t id         = 0; ///< Target sound macro, keymap, or nested layer identifier
    uint8_t  keyLow     = 0; ///< Lower key split boundary (0 to 127)
    uint8_t  keyHigh    = 0; ///< Upper key split boundary (0 to 127)
    int8_t   transpose  = 0; ///< Semitone transposition offset
    uint8_t  volume     = 0; ///< Element volume scale (0 to 127)
    uint8_t  panning    = 0; ///< Element panning override (0 to 127, or 0x80 for default)
    std::array<uint8_t, 3> reserved{}; ///< Alignment padding
    int16_t  prioOffset = 0; ///< Voice allocation priority offset for this layer element
};

// Chunk 5: PROJ_DATA Group Node (0x28 bytes). Defines instrument programs and sound effect banks.
struct MsmProjGroupData
{
    uint32_t nextOff    = 0; ///< Offset to next group node (0xFFFFFFFF indicates end of list)
    uint16_t id         = 0; ///< Project group identifier
    uint16_t type       = 0; ///< Group type (0 for song instrument bank, 1 for sound effect bank)
    uint32_t macroOff   = 0; ///< Offset to macro ID reference list relative to PROJ_DATA start
    uint32_t sampleOff  = 0; ///< Offset to sample ID reference list relative to PROJ_DATA start
    uint32_t curveOff   = 0; ///< Offset to curve ID reference list relative to PROJ_DATA start
    uint32_t keymapOff  = 0; ///< Offset to keymap ID reference list relative to PROJ_DATA start
    uint32_t layerOff   = 0; ///< Offset to layer ID reference list relative to PROJ_DATA start
    uint32_t normpageOff= 0; ///< Offset to normal MIDI program page table (type 0) or FX table (type 1)
    uint32_t drumpageOff= 0; ///< Offset to drum MIDI program page table (type 0 only)
    uint32_t midiSetupOff= 0;///< Offset to MIDI channel setup table (type 0 only)
};

// Chunk 5: FX_DATA Header (0x04 bytes). Header for sound effect dispatch tables.
struct MsmFxDataHeader
{
    uint16_t num      = 0; ///< Number of FX_TAB entries in this table
    uint16_t reserved = 0; ///< Reserved alignment field, always 0
};

// Chunk 5: FX_TAB Entry (0x0A bytes). Sound effect voice definition.
struct MsmFxTabEntry
{
    uint16_t id        = 0; ///< Sound effect identifier
    uint16_t macro     = 0; ///< Macro program identifier
    uint8_t  maxVoices = 0; ///< Maximum simultaneous polyphonic voices (1 to 64)
    uint8_t  priority  = 0; ///< Voice allocation priority (0 to 255)
    uint8_t  volume    = 0; ///< Default playback volume (0 to 127)
    uint8_t  panning   = 0; ///< Default stereo panning (0 to 127)
    uint8_t  key       = 0; ///< Base MIDI key note (0 to 127)
    uint8_t  vGroup    = 0; ///< Volume group index for master volume control
};

// Chunk 5: PAGE Entry (0x06 bytes). MIDI program change mapping entry.
struct MsmPageEntry
{
    uint16_t macro     = 0; ///< Target sound macro, keymap, or layer identifier
    uint8_t  prio      = 0; ///< Note priority for this program
    uint8_t  maxVoices = 0; ///< Voice limit for this program
    uint8_t  index     = 0; ///< MIDI program number (0 to 127, 0xFF indicates end of table)
    uint8_t  reserved  = 0; ///< Reserved alignment byte
};

// Chunk 5: MIDI Channel Setup (0x05 bytes). Per-channel default configuration.
struct MsmMidiChannelSetup
{
    uint8_t program = 0; ///< Default program number assigned to this MIDI channel
    uint8_t volume  = 0; ///< Default channel volume controller value (0 to 127)
    uint8_t panning = 0; ///< Default channel pan controller value (0 to 127)
    uint8_t unk03   = 0; ///< Channel reverberation send level
    uint8_t unk04   = 0; ///< Channel chorus send level
};

// Chunk 5: MIDI Setup Entry (0x54 bytes). Default channel states for a music sequence.
struct MsmMidiSetupEntry
{
    uint16_t songId   = 0; ///< Music sequence song identifier (0xFFFF indicates end of list)
    uint16_t reserved = 0; ///< Reserved alignment field
    std::array<MsmMidiChannelSetup, 16> channels{}; ///< Initial settings for MIDI channels 0 through 15
};

// Chunk 5: Track Entry (0x0C bytes). Pattern placement in MusyX sequence tracks.
struct MsmTrackEntry
{
    uint32_t time        = 0; ///< Sequence tick time for this event
    uint16_t pattern     = 0; ///< Pattern index, or 0xFFFE for loop marker, 0xFFFF for track end
    int8_t   transpose   = 0; ///< Track transposition in semitones (or loop target index on 0xFFFE)
    int8_t   velocityAdd = 0; ///< Track velocity offset
    std::array<uint8_t, 2> reserved{}; ///< Reserved alignment padding
};

// Chunk 5: Note Data Event (0x06 bytes). Note event or controller event in pattern streams.
struct MsmNoteData
{
    uint16_t time     = 0; ///< Relative tick delta from pattern start
    uint8_t  key      = 0; ///< MIDI note key (0 to 127), or control change command if bit 7 is set
    uint8_t  velocity = 0; ///< Note velocity (0 to 127), or controller parameter (0xFF/0xFF is end marker)
    uint16_t length   = 0; ///< Note duration in sequence ticks
};

// Chunk 5: SDIR Sample Entry (0x20 bytes). Matches MusyX SDIR_DATA_INTER format.
struct MsmSdirEntry
{
    uint16_t sampleId          = 0; ///< Sample identifier
    uint16_t referenceCount    = 0; ///< Reference count
    uint32_t sampleOffset      = 0; ///< Byte offset into group sample audio data in chunk 6
    uint32_t runtimeAddress    = 0; ///< Runtime memory address slot, must be 0 on disk
    uint32_t info              = 0; ///< Sample metadata packed as [baseKey:8][flags:8][sampleRate:16]
    uint32_t numSamplesAndFmt  = 0; ///< Sample count in lower 24 bits, format type in upper 8 bits
    uint32_t loopStartSample   = 0; ///< Loop start position in samples
    uint32_t loopLengthSamples = 0; ///< Loop length in samples (0 if non-looping)
    uint32_t adpcmParmOffset   = 0; ///< Byte offset to ADPCM coefficients relative to SDIR start
};

// Chunk 5: ADPCM Coefficients (0x28 bytes). Filter coefficients for DSP ADPCM decoding.
struct MsmAdpcmCoefs
{
    uint16_t bytesPerFrame = 8;    ///< Bytes per ADPCM frame (always 8 bytes = 14 samples)
    uint8_t  ps            = 0;    ///< Initial predictor and scale byte
    uint8_t  loopPs        = 0;    ///< Loop point predictor and scale byte
    int16_t  hist2         = 0;    ///< Initial history sample 2
    int16_t  hist1         = 0;    ///< Initial history sample 1
    std::array<int16_t, 16> coefs{}; ///< Eight pairs of 16-bit decoding coefficients
};

// Chunk 5: Complete Sample Definition with Coefficients (0x48 bytes).
struct MsmSdirSample
{
    MsmSdirEntry  entry; ///< Sample directory header (0x20 bytes)
    MsmAdpcmCoefs coefs; ///< DSP ADPCM decoding coefficients (0x28 bytes)
};

// @nodoc Raw byte blob paired with the source endianness it was read in.
struct EndianBlob
{
    std::vector<uint8_t> bytes;
    bool isBigEndian = false;
};

// Group Bank Container. Combines chunk 5 bank metadata and chunk 6 audio samples.
struct MsmGroup
{
    MsmGroupHeader header;                  ///< Group sub-header at start of chunk 5 (0x10 bytes)
    std::vector<MsmSdirSample> sdirSamples; ///< Array of parsed sample headers and coefficients in SDIR
    uint16_t sdirSentinelReferenceCount = 0xFFFF; ///< Reference count stored in sentinel entry
    EndianBlob poolData;                    ///< Sound macro, curve, keymap, and layer structures in chunk 5
    EndianBlob projData;                    ///< Project sound bank and program mapping structures in chunk 5
    EndianBlob sngData;                     ///< MusyX sequence ARR track and pattern data in chunk 5
    EndianBlob sampData;                    ///< Raw ADPCM audio sample stream in chunk 6
};

// Top-Level Asset Representation for .msm files.
struct MsmContainer : public esfa::interface::ParsedAsset
{
    static constexpr size_t kChunkCount = 9;

    uint32_t version   = 0; ///< Format version number
    uint32_t fileSize  = 0; ///< Total file size in bytes
    uint32_t reserved0 = 0; ///< Reserved alignment field

    std::array<uint32_t, kChunkCount> chunkOffsets{}; ///< Absolute file offsets for chunks 0 through 8
    std::array<uint32_t, kChunkCount> chunkSizes{};   ///< Byte sizes for chunks 0 through 8

    std::array<uint8_t, 8> headerPadding{}; ///< Header alignment padding bytes from 0x58 to 0x60

    MsmInfo info;                                      ///< Chunk 0: system audio configuration (MSM_INFO)
    std::vector<MsmAuxParam> auxParams;                ///< Chunk 1: audio effects parameter array (MSM_AUXPARAM)
    std::vector<MsmGroupDirEntry> groupDirectory;      ///< Chunk 2: sound group directory (MSM_GRP_INFO)
    std::vector<MsmSequenceDirEntry> sequenceDirectory;///< Chunk 3: music sequence directory (MSM_SONG_INFO)
    std::vector<MsmSeEntry> seEntries;                 ///< Chunk 4: parsed sound effect definitions (MSM_SE)
    std::vector<uint8_t> chunk4Raw;                    ///< Chunk 4: raw bytes in source byte order
    std::vector<uint8_t> chunk5Backing;                ///< Chunk 5: raw backing bytes preserving inter-group gaps
    std::vector<uint8_t> chunk6Backing;                ///< Chunk 6: raw backing bytes preserving sample gaps
    std::vector<MsmGroup> groups;                      ///< Chunks 5 and 6: sound groups containing instrument banks and audio samples
    std::vector<uint16_t> chunk7Entries;               ///< Chunk 7: sequence index lookup table entries
    EndianBlob chunk7Raw;                              ///< Chunk 7: dummy ARR stream in source byte order
    std::vector<uint8_t> chunk8Raw;                    ///< Chunk 8: auxiliary sequence metadata table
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
