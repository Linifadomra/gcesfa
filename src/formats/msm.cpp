/**
 * @file msm.cpp
 *
 * Reader/writer for the .msm (GSND) audio container format.
 */

#include <cstring>
#include <stdexcept>

#include "gcesfa/formats/msm.hpp"

#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/interface/registry.hpp"

namespace {

using namespace gcesfa::formats;

constexpr char kMagic[4] = {'G', 'S', 'N', 'D'};

constexpr size_t kGroupDirEntrySize    = 0x20;
constexpr size_t kSequenceDirEntrySize = 0x10;
constexpr size_t kGroupHeaderSize      = 0x10; // 4x u32
constexpr size_t kSdirEntrySize        = 0x20;
constexpr size_t kAdpcmCoefsSize       = 0x28; // 2+1+1+2+2+32
constexpr size_t kAuxParamEntrySize    = 0x28; // type(1)+pad(3)+union(0x24)

std::vector<uint8_t> ReadRawBlob(esfa::binary::Reader& reader, uint32_t offset, uint32_t size)
{
    std::vector<uint8_t> data(size);
    if (size > 0)
    {
        reader.Seek(offset, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(data.data()), static_cast<int32_t>(size));
    }
    return data;
}

void WriteRawBlob(esfa::binary::Writer& writer, uint32_t offset, const std::vector<uint8_t>& data)
{
    if (!data.empty())
    {
        writer.Seek(static_cast<int64_t>(offset), esfa::stream::SeekOffsetType::Start);
        writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(data.data())), data.size());
    }
}

std::vector<MsmSdirSample> ReadSdirEntries(esfa::binary::Reader& reader, uint32_t sdirAbsOffset)
{
    std::vector<MsmSdirSample> samples;

    reader.Seek(sdirAbsOffset, esfa::stream::SeekOffsetType::Start);

    while (true)
    {
        MsmSdirEntry entry;
        entry.sampleId  = reader.ReadUInt16();
        entry.reserved0 = reader.ReadUInt16();

        if (entry.sampleId == 0xFFFF && entry.reserved0 == 0xFFFF)
        {
            break; // sentinel. end of list
        }

        entry.sampleOffset      = reader.ReadUInt32();
        entry.unknown0          = reader.ReadUInt32();
        entry.pitch             = reader.ReadUByte();
        entry.reserved1         = reader.ReadUByte();
        entry.sampleRate        = reader.ReadUInt16();
        entry.numSamplesAndFmt  = reader.ReadUInt32();
        entry.loopStartSample   = reader.ReadUInt32();
        entry.loopLengthSamples = reader.ReadUInt32();
        entry.adpcmParmOffset   = reader.ReadUInt32();

        uint64_t nextEntryPos = sdirAbsOffset; // recomputed below via seek math
        (void)nextEntryPos;

        MsmAdpcmCoefs coefs;
        reader.Seek(sdirAbsOffset + entry.adpcmParmOffset, esfa::stream::SeekOffsetType::Start);
        coefs.bytesPerFrame = reader.ReadUInt16();
        coefs.ps            = reader.ReadUByte();
        coefs.loopPs        = reader.ReadUByte();
        coefs.hist2         = reader.ReadInt16();
        coefs.hist1         = reader.ReadInt16();
        for (auto& coef : coefs.coefs)
        {
            coef = reader.ReadInt16();
        }

        samples.push_back(MsmSdirSample{entry, coefs});

        reader.Seek(
            sdirAbsOffset + static_cast<uint32_t>(samples.size() * kSdirEntrySize),
            esfa::stream::SeekOffsetType::Start);
    }

    return samples;
}

void WriteSdirEntries(
    esfa::binary::Writer& writer,
    uint32_t sdirAbsOffset,
    const std::vector<MsmSdirSample>& samples)
{
    uint32_t entryCursor = sdirAbsOffset;
    for (const auto& sample : samples)
    {
        writer.Seek(static_cast<int64_t>(entryCursor), esfa::stream::SeekOffsetType::Start);

        writer.Write(sample.entry.sampleId);
        writer.Write(sample.entry.reserved0);
        writer.Write(sample.entry.sampleOffset);
        writer.Write(sample.entry.unknown0);
        writer.Write(sample.entry.pitch);
        writer.Write(sample.entry.reserved1);
        writer.Write(sample.entry.sampleRate);
        writer.Write(sample.entry.numSamplesAndFmt);
        writer.Write(sample.entry.loopStartSample);
        writer.Write(sample.entry.loopLengthSamples);
        writer.Write(sample.entry.adpcmParmOffset);

        uint32_t coefAbsOffset = sdirAbsOffset + sample.entry.adpcmParmOffset;
        writer.Seek(static_cast<int64_t>(coefAbsOffset), esfa::stream::SeekOffsetType::Start);
        writer.Write(sample.coefs.bytesPerFrame);
        writer.Write(sample.coefs.ps);
        writer.Write(sample.coefs.loopPs);
        writer.Write(sample.coefs.hist2);
        writer.Write(sample.coefs.hist1);
        for (int16_t coef : sample.coefs.coefs)
        {
            writer.Write(coef);
        }

        entryCursor += static_cast<uint32_t>(kSdirEntrySize);
    }

    // Terminator sentinel.
    writer.Seek(static_cast<int64_t>(entryCursor), esfa::stream::SeekOffsetType::Start);
    writer.Write(static_cast<uint16_t>(0xFFFF));
    writer.Write(static_cast<uint16_t>(0xFFFF));
}

// One group's full chunk-5 (+ chunk-6) payload.

MsmGroup ReadGroup(
    esfa::binary::Reader& reader,
    uint32_t chunk5Offset,
    uint32_t chunk6Offset,
    const MsmGroupDirEntry& dirEntry)
{
    MsmGroup group;

    uint32_t bankAbsOffset = chunk5Offset + dirEntry.bankOffset;

    reader.Seek(bankAbsOffset, esfa::stream::SeekOffsetType::Start);
    group.header.poolOffset    = reader.ReadUInt32();
    group.header.projOffset    = reader.ReadUInt32();
    group.header.sdirOffset    = reader.ReadUInt32();
    group.header.sngBaseOffset = reader.ReadUInt32();

    uint32_t poolSize = group.header.projOffset - group.header.poolOffset;
    uint32_t projSize = group.header.sdirOffset - group.header.projOffset;
    uint32_t sngSize  = dirEntry.bankSize - group.header.sngBaseOffset;

    group.poolData = ReadRawBlob(reader, bankAbsOffset + group.header.poolOffset, poolSize);
    group.projData = ReadRawBlob(reader, bankAbsOffset + group.header.projOffset, projSize);
    group.sngData  = ReadRawBlob(reader, bankAbsOffset + group.header.sngBaseOffset, sngSize);

    group.sdirSamples = ReadSdirEntries(reader, bankAbsOffset + group.header.sdirOffset);

    uint32_t sampAbsOffset = chunk6Offset + dirEntry.sampDataOffset;
    group.sampData = ReadRawBlob(reader, sampAbsOffset, dirEntry.sampDataSize);

    return group;
}

void WriteGroup(
    esfa::binary::Writer& writer,
    uint32_t chunk5Offset,
    uint32_t chunk6Offset,
    const MsmGroupDirEntry& dirEntry,
    const MsmGroup& group)
{
    uint32_t bankAbsOffset = chunk5Offset + dirEntry.bankOffset;

    writer.Seek(static_cast<int64_t>(bankAbsOffset), esfa::stream::SeekOffsetType::Start);
    writer.Write(group.header.poolOffset);
    writer.Write(group.header.projOffset);
    writer.Write(group.header.sdirOffset);
    writer.Write(group.header.sngBaseOffset);

    WriteRawBlob(writer, bankAbsOffset + group.header.poolOffset, group.poolData);
    WriteRawBlob(writer, bankAbsOffset + group.header.projOffset, group.projData);
    WriteRawBlob(writer, bankAbsOffset + group.header.sngBaseOffset, group.sngData);

    WriteSdirEntries(writer, bankAbsOffset + group.header.sdirOffset, group.sdirSamples);

    uint32_t sampAbsOffset = chunk6Offset + dirEntry.sampDataOffset;
    WriteRawBlob(writer, sampAbsOffset, group.sampData);
}

} // anonymous namespace

namespace gcesfa::formats {

std::shared_ptr<esfa::interface::ParsedAsset> ParseMsm(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& /*meta*/,
    std::any& /*ctx*/)
{
    auto msm = std::make_shared<MsmContainer>();

    char magic[4];
    reader.Read(magic, 4);
    if (std::memcmp(magic, kMagic, 4) != 0)
    {
        throw std::runtime_error("ParseMsm: bad magic, expected 'GSND'");
    }

    msm->version   = reader.ReadUInt32();
    /* file size */ reader.ReadUInt32(); // recomputed to be whatever the final export ends up being
    msm->reserved0 = reader.ReadUInt32();

    for (size_t i = 0; i < MsmContainer::kChunkCount; ++i)
    {
        msm->chunkOffsets[i] = reader.ReadUInt32();
        msm->chunkSizes[i]   = reader.ReadUInt32();
    }

    reader.Read(reinterpret_cast<char*>(msm->headerPadding.data()),
                static_cast<int32_t>(msm->headerPadding.size()));

    // Chunk 0: MSM_INFO (typed, field-swapped)
    reader.Seek(msm->chunkOffsets[0], esfa::stream::SeekOffsetType::Start);
    msm->info.voices      = reader.ReadByte();
    msm->info.music       = reader.ReadByte();
    msm->info.sfx         = reader.ReadByte();
    msm->info.grpMax      = reader.ReadByte();
    msm->info.musMax      = reader.ReadUInt16();
    msm->info.seMax       = reader.ReadUInt16();
    msm->info.musChanMax  = reader.ReadByte();
    msm->info.stackDepthA = reader.ReadByte();
    msm->info.stackDepthB = reader.ReadByte();
    msm->info.surroundF   = reader.ReadByte();
    reader.Read(reinterpret_cast<char*>(msm->info.unkC.data()),
                static_cast<int32_t>(msm->info.unkC.size()));
    msm->info.auxParamA  = reader.ReadByte();
    msm->info.auxParamB  = reader.ReadByte();
    msm->info.minMem       = reader.ReadInt32();
    msm->info.aramSize     = reader.ReadInt32();
    msm->info.grpBufSizeA  = reader.ReadInt32();
    msm->info.grpBufSizeB  = reader.ReadInt32();
    msm->info.dummyMusSize = reader.ReadInt32();
    msm->info.unk24        = reader.ReadInt32();
    msm->info.baseGrpNum  = reader.ReadByte();
    reader.Read(reinterpret_cast<char*>(msm->info.baseGrp.data()),
                static_cast<int32_t>(msm->info.baseGrp.size()));

    // Chunk 1: MSM_AUXPARAM array (typed, field-swapped by type)
    size_t auxParamCount = msm->chunkSizes[1] / kAuxParamEntrySize;
    msm->auxParams.resize(auxParamCount);
    for (size_t i = 0; i < auxParamCount; ++i)
    {
        reader.Seek(
            msm->chunkOffsets[1] + static_cast<uint32_t>(i * kAuxParamEntrySize),
            esfa::stream::SeekOffsetType::Start);

        MsmAuxParam& aux = msm->auxParams[i];
        aux.type = reader.ReadByte();
        reader.Read(reinterpret_cast<char*>(aux.pad.data()), static_cast<int32_t>(aux.pad.size()));

        size_t consumed = 0;
        switch (static_cast<MsmAuxParamType>(aux.type))
        {
            case MsmAuxParamType::ReverbHi:
                aux.revHi.tempDisableFX = reader.ReadUInt32();
                aux.revHi.coloration    = reader.ReadSingle();
                aux.revHi.mix           = reader.ReadSingle();
                aux.revHi.time          = reader.ReadSingle();
                aux.revHi.damping       = reader.ReadSingle();
                aux.revHi.preDelay      = reader.ReadSingle();
                aux.revHi.crosstalk     = reader.ReadSingle();
                consumed = 4 * 7;
                break;
            case MsmAuxParamType::ReverbStd:
                aux.revStd.tempDisableFX = reader.ReadUInt32();
                aux.revStd.coloration    = reader.ReadSingle();
                aux.revStd.mix           = reader.ReadSingle();
                aux.revStd.time          = reader.ReadSingle();
                aux.revStd.damping       = reader.ReadSingle();
                aux.revStd.preDelay      = reader.ReadSingle();
                consumed = 4 * 6;
                break;
            case MsmAuxParamType::Chorus:
                aux.chorus.baseDelay = reader.ReadUInt32();
                aux.chorus.variation = reader.ReadUInt32();
                aux.chorus.period    = reader.ReadUInt32();
                consumed = 4 * 3;
                break;
            case MsmAuxParamType::Delay:
                for (auto& v : aux.delay.delay) v = reader.ReadUInt32();
                for (auto& v : aux.delay.feedback) v = reader.ReadUInt32();
                for (auto& v : aux.delay.output) v = reader.ReadUInt32();
                consumed = 4 * 9;
                break;
            default:
                break;
        }

        aux.unionTail.resize(MsmAuxParam::kUnionSize - consumed);
        if (!aux.unionTail.empty())
        {
            reader.Read(reinterpret_cast<char*>(aux.unionTail.data()),
                        static_cast<int32_t>(aux.unionTail.size()));
        }
    }

    // Uncharted chunks
    msm->chunk4Raw = ReadRawBlob(reader, msm->chunkOffsets[4], msm->chunkSizes[4]);
    msm->chunk7Raw = ReadRawBlob(reader, msm->chunkOffsets[7], msm->chunkSizes[7]);
    msm->chunk8Raw = ReadRawBlob(reader, msm->chunkOffsets[8], msm->chunkSizes[8]);

    // Chunk 2: group directory (typed)
    size_t groupCount = msm->chunkSizes[2] / kGroupDirEntrySize;
    msm->groupDirectory.resize(groupCount);
    for (size_t i = 0; i < groupCount; ++i)
    {
        reader.Seek(
            msm->chunkOffsets[2] + static_cast<uint32_t>(i * kGroupDirEntrySize),
            esfa::stream::SeekOffsetType::Start);

        MsmGroupDirEntry& entry = msm->groupDirectory[i];
        entry.groupId        = reader.ReadUInt16();
        entry.bankCount       = reader.ReadUByte();
        entry.reserved0       = reader.ReadUByte();
        entry.bankOffset      = reader.ReadUInt32();
        entry.bankSize        = reader.ReadUInt32();
        entry.sampDataOffset  = reader.ReadUInt32();
        entry.sampDataSize    = reader.ReadUInt32();
        reader.Read(reinterpret_cast<char*>(entry.padding.data()),
                    static_cast<int32_t>(entry.padding.size()));
    }

    // Chunk 3: sequence directory (typed)
    size_t seqCount = msm->chunkSizes[3] / kSequenceDirEntrySize;
    msm->sequenceDirectory.resize(seqCount);
    for (size_t i = 0; i < seqCount; ++i)
    {
        reader.Seek(
            msm->chunkOffsets[3] + static_cast<uint32_t>(i * kSequenceDirEntrySize),
            esfa::stream::SeekOffsetType::Start);

        MsmSequenceDirEntry& entry = msm->sequenceDirectory[i];
        entry.sequenceGroupId = reader.ReadUInt16();
        entry.reserved0       = reader.ReadUInt16();
        entry.sngOffset       = reader.ReadUInt32();
        entry.sngSize         = reader.ReadUInt32();
        reader.Read(reinterpret_cast<char*>(entry.unknownTail.data()),
                    static_cast<int32_t>(entry.unknownTail.size()));
    }

    // Chunks 5 + 6: per-group payloads
    msm->groups.resize(groupCount);
    for (size_t i = 0; i < groupCount; ++i)
    {
        if (msm->groupDirectory[i].bankCount > 0)
        {
            msm->groups[i] = ReadGroup(
                reader, msm->chunkOffsets[5], msm->chunkOffsets[6], msm->groupDirectory[i]);
        }
    }

    return msm;
}

void ExportMsm(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto msm = std::static_pointer_cast<MsmContainer>(asset);

    writer.Write(reinterpret_cast<char*>(const_cast<char*>(kMagic)), 4);
    writer.Write(msm->version);
    writer.Write(static_cast<uint32_t>(writer.GetLength())); // placeholder
    writer.Write(msm->reserved0);

    for (size_t i = 0; i < MsmContainer::kChunkCount; ++i)
    {
        writer.Write(msm->chunkOffsets[i]);
        writer.Write(msm->chunkSizes[i]);
    }

    writer.Write(reinterpret_cast<char*>(msm->headerPadding.data()), msm->headerPadding.size());

    writer.Seek(static_cast<int64_t>(msm->chunkOffsets[0]), esfa::stream::SeekOffsetType::Start);
    writer.Write(msm->info.voices);
    writer.Write(msm->info.music);
    writer.Write(msm->info.sfx);
    writer.Write(msm->info.grpMax);
    writer.Write(msm->info.musMax);
    writer.Write(msm->info.seMax);
    writer.Write(msm->info.musChanMax);
    writer.Write(msm->info.stackDepthA);
    writer.Write(msm->info.stackDepthB);
    writer.Write(msm->info.surroundF);
    writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(msm->info.unkC.data())),
                  msm->info.unkC.size());
    writer.Write(msm->info.auxParamA);
    writer.Write(msm->info.auxParamB);
    writer.Write(msm->info.minMem);
    writer.Write(msm->info.aramSize);
    writer.Write(msm->info.grpBufSizeA);
    writer.Write(msm->info.grpBufSizeB);
    writer.Write(msm->info.dummyMusSize);
    writer.Write(msm->info.unk24);
    writer.Write(msm->info.baseGrpNum);
    writer.Write(reinterpret_cast<char*>(const_cast<int8_t*>(msm->info.baseGrp.data())),
                  msm->info.baseGrp.size());

    for (size_t i = 0; i < msm->auxParams.size(); ++i)
    {
        writer.Seek(
            static_cast<int64_t>(msm->chunkOffsets[1] + i * kAuxParamEntrySize),
            esfa::stream::SeekOffsetType::Start);

        const MsmAuxParam& aux = msm->auxParams[i];
        writer.Write(aux.type);
        writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(aux.pad.data())), aux.pad.size());

        switch (static_cast<MsmAuxParamType>(aux.type))
        {
            case MsmAuxParamType::ReverbHi:
                writer.Write(aux.revHi.tempDisableFX);
                writer.Write(aux.revHi.coloration);
                writer.Write(aux.revHi.mix);
                writer.Write(aux.revHi.time);
                writer.Write(aux.revHi.damping);
                writer.Write(aux.revHi.preDelay);
                writer.Write(aux.revHi.crosstalk);
                break;
            case MsmAuxParamType::ReverbStd:
                writer.Write(aux.revStd.tempDisableFX);
                writer.Write(aux.revStd.coloration);
                writer.Write(aux.revStd.mix);
                writer.Write(aux.revStd.time);
                writer.Write(aux.revStd.damping);
                writer.Write(aux.revStd.preDelay);
                break;
            case MsmAuxParamType::Chorus:
                writer.Write(aux.chorus.baseDelay);
                writer.Write(aux.chorus.variation);
                writer.Write(aux.chorus.period);
                break;
            case MsmAuxParamType::Delay:
                for (uint32_t v : aux.delay.delay) writer.Write(v);
                for (uint32_t v : aux.delay.feedback) writer.Write(v);
                for (uint32_t v : aux.delay.output) writer.Write(v);
                break;
            default:
                break;
        }

        if (!aux.unionTail.empty())
        {
            writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(aux.unionTail.data())),
                          aux.unionTail.size());
        }
    }

    WriteRawBlob(writer, msm->chunkOffsets[4], msm->chunk4Raw);
    WriteRawBlob(writer, msm->chunkOffsets[7], msm->chunk7Raw);
    WriteRawBlob(writer, msm->chunkOffsets[8], msm->chunk8Raw);

    for (size_t i = 0; i < msm->groupDirectory.size(); ++i)
    {
        const MsmGroupDirEntry& entry = msm->groupDirectory[i];

        writer.Seek(
            static_cast<int64_t>(msm->chunkOffsets[2] + i * kGroupDirEntrySize),
            esfa::stream::SeekOffsetType::Start);

        writer.Write(entry.groupId);
        writer.Write(entry.bankCount);
        writer.Write(entry.reserved0);
        writer.Write(entry.bankOffset);
        writer.Write(entry.bankSize);
        writer.Write(entry.sampDataOffset);
        writer.Write(entry.sampDataSize);
        writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(entry.padding.data())),
                      entry.padding.size());
    }

    for (size_t i = 0; i < msm->sequenceDirectory.size(); ++i)
    {
        const MsmSequenceDirEntry& entry = msm->sequenceDirectory[i];

        writer.Seek(
            static_cast<int64_t>(msm->chunkOffsets[3] + i * kSequenceDirEntrySize),
            esfa::stream::SeekOffsetType::Start);

        writer.Write(entry.sequenceGroupId);
        writer.Write(entry.reserved0);
        writer.Write(entry.sngOffset);
        writer.Write(entry.sngSize);
        writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(entry.unknownTail.data())),
                      entry.unknownTail.size());
    }

    for (size_t i = 0; i < msm->groupDirectory.size(); ++i)
    {
        if (msm->groupDirectory[i].bankCount > 0)
        {
            WriteGroup(
                writer, msm->chunkOffsets[5], msm->chunkOffsets[6],
                msm->groupDirectory[i], msm->groups[i]);
        }
    }
}

void RegisterMsm(esfa::interface::Registry& registry)
{
    registry.RegisterReader("msm", ParseMsm);
    registry.RegisterWriter("msm", ExportMsm);
}

} // namespace gcesfa::formats
