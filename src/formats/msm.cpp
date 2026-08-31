/**
 * @file msm.cpp
 *
 * Reader/writer for the .msm (GSND) audio container format.
 */

#include <cstring>
#include <unordered_set>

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

void SwapU16At(std::vector<uint8_t>& data, size_t offset)
{
    std::swap(data[offset], data[offset + 1]);
}

void SwapU32At(std::vector<uint8_t>& data, size_t offset)
{
    std::swap(data[offset + 0], data[offset + 3]);
    std::swap(data[offset + 1], data[offset + 2]);
}

// POOL_DATA: 4x u32 (macroOff, curveOff, keymapOff, layerOff), followed by MEM_DATA chains.
constexpr size_t kPoolDataHeaderSize = 0x10;
constexpr size_t kMemDataHeaderSize  = 0x8;
constexpr size_t kMstepSize          = 0x8;
constexpr size_t kKeymapEntrySize    = 0x8;
constexpr size_t kLayerEntrySize     = 0xC;

enum class PoolChainKind
{
    Macro,
    Curve,
    Keymap,
    Layer,
};

uint32_t ReadU32At(const std::vector<uint8_t>& data, size_t offset, bool isBigEndian = true)
{
    if (isBigEndian)
    {
        return (static_cast<uint32_t>(data[offset + 0]) << 24) |
               (static_cast<uint32_t>(data[offset + 1]) << 16) |
               (static_cast<uint32_t>(data[offset + 2]) << 8) |
               static_cast<uint32_t>(data[offset + 3]);
    }
    return static_cast<uint32_t>(data[offset + 0]) |
           (static_cast<uint32_t>(data[offset + 1]) << 8) |
           (static_cast<uint32_t>(data[offset + 2]) << 16) |
           (static_cast<uint32_t>(data[offset + 3]) << 24);
}

uint16_t ReadU16At(const std::vector<uint8_t>& data, size_t offset, bool isBigEndian = true)
{
    if (isBigEndian)
    {
        return static_cast<uint16_t>((static_cast<uint16_t>(data[offset + 0]) << 8) | data[offset + 1]);
    }
    return static_cast<uint16_t>(data[offset + 0] | (static_cast<uint16_t>(data[offset + 1]) << 8));
}

void SwapMacroPayload(std::vector<uint8_t>& poolData, size_t payloadStart, size_t payloadEnd, bool isSourceBigEndian = true)
{
    size_t pos = payloadStart;
    while (pos + kMstepSize <= payloadEnd && pos + kMstepSize <= poolData.size())
    {
        uint32_t para0 = ReadU32At(poolData, pos, isSourceBigEndian);
        SwapU32At(poolData, pos);
        SwapU32At(poolData, pos + 4);
        if ((para0 & 0x7fu) == 0)
        {
            break;
        }
        pos += kMstepSize;
    }
}

void SwapKeymapPayload(std::vector<uint8_t>& poolData, size_t payloadStart, size_t payloadEnd)
{
    size_t pos = payloadStart;
    while (pos + kKeymapEntrySize <= payloadEnd && pos + kKeymapEntrySize <= poolData.size())
    {
        SwapU16At(poolData, pos + 0x0); // id
        SwapU16At(poolData, pos + 0x4); // prioOffset
        pos += kKeymapEntrySize;
    }
}

void SwapLayerPayload(std::vector<uint8_t>& poolData, size_t payloadStart, size_t payloadEnd, bool isSourceBigEndian = true)
{
    if (payloadStart + 4 > poolData.size() || payloadStart + 4 > payloadEnd)
    {
        return;
    }

    uint32_t num = ReadU32At(poolData, payloadStart, isSourceBigEndian);
    SwapU32At(poolData, payloadStart);

    size_t pos = payloadStart + 4;
    for (uint32_t i = 0; i < num && pos + kLayerEntrySize <= payloadEnd &&
                         pos + kLayerEntrySize <= poolData.size();
         ++i)
    {
        SwapU16At(poolData, pos + 0x0); // id
        SwapU16At(poolData, pos + 0x6); // prioOffset
        pos += kLayerEntrySize;
    }
}

void SwapMemDataChain(std::vector<uint8_t>& poolData, size_t chainStart, PoolChainKind kind, bool isSourceBigEndian = true)
{
    size_t node = chainStart;
    uint32_t guard = 0;

    while (node + 4 <= poolData.size() && guard++ < 4096)
    {
        uint32_t nextOff = ReadU32At(poolData, node + 0x0, isSourceBigEndian);
        SwapU32At(poolData, node + 0x0);

        if (nextOff == 0xFFFFFFFF)
        {
            break;
        }

        if (node + kMemDataHeaderSize > poolData.size())
        {
            break;
        }

        SwapU16At(poolData, node + 0x4); // id

        size_t payloadStart = node + kMemDataHeaderSize;
        size_t payloadEnd   = node + nextOff;
        if (payloadEnd > poolData.size())
        {
            payloadEnd = poolData.size();
        }

        switch (kind)
        {
        case PoolChainKind::Macro:
            SwapMacroPayload(poolData, payloadStart, payloadEnd, isSourceBigEndian);
            break;
        case PoolChainKind::Keymap:
            SwapKeymapPayload(poolData, payloadStart, payloadEnd);
            break;
        case PoolChainKind::Layer:
            SwapLayerPayload(poolData, payloadStart, payloadEnd, isSourceBigEndian);
            break;
        case PoolChainKind::Curve:
            break;
        }

        node += nextOff;
    }
}

void SwapPoolData(std::vector<uint8_t>& poolData, bool isSourceBigEndian = true)
{
    if (poolData.size() < kPoolDataHeaderSize)
    {
        return;
    }

    uint32_t macroOff  = ReadU32At(poolData, 0x0, isSourceBigEndian);
    uint32_t curveOff  = ReadU32At(poolData, 0x4, isSourceBigEndian);
    uint32_t keymapOff = ReadU32At(poolData, 0x8, isSourceBigEndian);
    uint32_t layerOff  = ReadU32At(poolData, 0xC, isSourceBigEndian);

    SwapU32At(poolData, 0x0);
    SwapU32At(poolData, 0x4);
    SwapU32At(poolData, 0x8);
    SwapU32At(poolData, 0xC);

    if (macroOff != 0 && macroOff < poolData.size())
    {
        SwapMemDataChain(poolData, macroOff, PoolChainKind::Macro, isSourceBigEndian);
    }
    if (curveOff != 0 && curveOff < poolData.size())
    {
        SwapMemDataChain(poolData, curveOff, PoolChainKind::Curve, isSourceBigEndian);
    }
    if (keymapOff != 0 && keymapOff < poolData.size())
    {
        SwapMemDataChain(poolData, keymapOff, PoolChainKind::Keymap, isSourceBigEndian);
    }
    if (layerOff != 0 && layerOff < poolData.size())
    {
        SwapMemDataChain(poolData, layerOff, PoolChainKind::Layer, isSourceBigEndian);
    }
}

// Entries end at 0xFFFF. 0x8000 marks an inclusive range: masked value = start,
// next u16 = end. Otherwise, the entry is a single ID.
void SwapIdRefList(std::vector<uint8_t>& data, size_t listStart, bool isSourceBigEndian = true)
{
    size_t pos = listStart;
    uint32_t guard = 0;

    while (pos + 2 <= data.size() && guard++ < 65536)
    {
        uint16_t entry = ReadU16At(data, pos, isSourceBigEndian);

        if (entry == 0xFFFF)
        {
            SwapU16At(data, pos);
            break;
        }

        bool isRange = (entry & 0x8000) != 0;
        SwapU16At(data, pos);
        pos += 2;

        if (isRange)
        {
            if (pos + 2 > data.size())
            {
                break;
            }
            SwapU16At(data, pos); // range end word
            pos += 2;
        }
    }
}

// FX_DATA: num(u16) + reserved(u16), followed by `num` FX_TAB entries.
// FX_TAB: id(u16) + macro(u16) + maxVoices/priority/volume/panning/key/vGroup
constexpr size_t kGroupDataNodeSize = 0x28;
constexpr size_t kFxDataHeaderSize = 0x4;
constexpr size_t kFxTabEntrySize   = 0xA;

void SwapFxData(std::vector<uint8_t>& projData, size_t fxDataOffset, bool isSourceBigEndian = true)
{
    if (fxDataOffset + kFxDataHeaderSize > projData.size())
    {
        return;
    }

    uint16_t num = ReadU16At(projData, fxDataOffset, isSourceBigEndian);

    SwapU16At(projData, fxDataOffset + 0x0); // num

    size_t tab = fxDataOffset + kFxDataHeaderSize;
    for (uint16_t i = 0; i < num && tab + kFxTabEntrySize <= projData.size(); ++i)
    {
        SwapU16At(projData, tab + 0x0); // id
        SwapU16At(projData, tab + 0x2); // macro
        tab += kFxTabEntrySize;
    }
}

void SwapMidiSetup(std::vector<uint8_t>& projData, size_t start, bool isSourceBigEndian = true);

// PAGE: u16 macro + prio/maxVoices/index/reserved. Terminated by index==0xFF.
void SwapPageTable(std::vector<uint8_t>& projData, size_t pageOff)
{
    if (pageOff == 0 || pageOff >= projData.size())
    {
        return;
    }

    size_t pos = pageOff;
    uint32_t guard = 0;
    while (pos + 6 <= projData.size() && guard++ < 256)
    {
        if (projData[pos + 4] == 0xFF)
        {
            break;
        }
        SwapU16At(projData, pos); // macro id (layer/keymap/macro)
        pos += 6;
    }
}

void SwapProjData(std::vector<uint8_t>& projData, bool isSourceBigEndian = true)
{
    size_t node = 0;
    uint32_t guard = 0;

    auto readU32 = [&](size_t offset) {
        return ReadU32At(projData, offset, isSourceBigEndian);
    };

    while (node + kGroupDataNodeSize <= projData.size() && guard++ < 4096)
    {
        uint32_t nextOff    = readU32(node + 0x0);

        if (nextOff == 0xFFFFFFFF)
        {
            SwapU32At(projData, node + 0x0);
            break;
        }

        uint32_t macroOff   = readU32(node + 0x8);
        uint32_t sampleOff  = readU32(node + 0xC);
        uint32_t curveOff   = readU32(node + 0x10);
        uint32_t keymapOff  = readU32(node + 0x14);
        uint32_t layerOff   = readU32(node + 0x18);
        uint32_t unionFirst = readU32(node + 0x1C);
        uint16_t type       = ReadU16At(projData, node + 0x6, isSourceBigEndian);

        SwapU32At(projData, node + 0x0);  // nextOff
        SwapU16At(projData, node + 0x4);  // id
        SwapU16At(projData, node + 0x6);  // type
        SwapU32At(projData, node + 0x8);  // macroOff
        SwapU32At(projData, node + 0xC);  // sampleOff
        SwapU32At(projData, node + 0x10); // curveOff
        SwapU32At(projData, node + 0x14); // keymapOff
        SwapU32At(projData, node + 0x18); // layerOff

        if (type == 0)
        {
            uint32_t normpageOff  = unionFirst;
            uint32_t drumpageOff  = readU32(node + 0x20);
            uint32_t midiSetupOff = readU32(node + 0x24);
            SwapU32At(projData, node + 0x1C);
            SwapU32At(projData, node + 0x20);
            SwapU32At(projData, node + 0x24);
            if (midiSetupOff != 0 && midiSetupOff < projData.size())
            {
                SwapMidiSetup(projData, midiSetupOff, isSourceBigEndian);
            }
            if (normpageOff != 0 && normpageOff < projData.size())
            {
                SwapPageTable(projData, normpageOff);
            }
            if (drumpageOff != 0 && drumpageOff < projData.size())
            {
                SwapPageTable(projData, drumpageOff);
            }
        }
        else
        {
            SwapU32At(projData, node + 0x1C);
            if (unionFirst != 0 && unionFirst < projData.size())
            {
                SwapFxData(projData, unionFirst, isSourceBigEndian);
            }
        }

        for (uint32_t off : {macroOff, sampleOff, curveOff, keymapOff, layerOff})
        {
            if (off != 0)
            {
                SwapIdRefList(projData, off, isSourceBigEndian);
            }
        }

        node = nextOff;
    }
}

constexpr size_t kArrHeaderSize      = 0x58; // tTab, pTab, tmTab, mTrack, info
constexpr size_t kTrackTabEntryCount = 64;
constexpr size_t kTEntrySize         = 0xC;
constexpr size_t kMidiSetupHeaderSize = 0x4;
constexpr size_t kMidiChannelSetupSize = 0x5;
constexpr size_t kMidiChannelCount    = 16;
constexpr size_t kMidiSetupEntrySize  = kMidiSetupHeaderSize + kMidiChannelCount * kMidiChannelSetupSize; // 0x54

void SwapTEntryChain(std::vector<uint8_t>& arrData, size_t start, std::unordered_set<size_t>& visited, bool isSourceBigEndian = true)
{
    size_t pos = start;
    while (pos + kTEntrySize <= arrData.size())
    {
        if (!visited.insert(pos).second)
        {
            break;
        }

        uint16_t pattern = ReadU16At(arrData, pos + 0x8, isSourceBigEndian);

        SwapU32At(arrData, pos + 0x0); // time
        SwapU16At(arrData, pos + 0x8); // pattern

        if (pattern == 0xFFFE)
        {
            SwapU16At(arrData, pos + 0xA); // loop target index
            break;
        }
        if (pattern == 0xFFFF)
        {
            break;
        }
        pos += kTEntrySize;
    }
}

void SwapMidiSetup(std::vector<uint8_t>& arrData, size_t start, bool isSourceBigEndian)
{
    size_t pos = start;
    while (pos + kMidiSetupHeaderSize <= arrData.size())
    {
        uint16_t songId = ReadU16At(arrData, pos, isSourceBigEndian);

        SwapU16At(arrData, pos + 0x0); // songId
        if (songId == 0xFFFF)
        {
            break;
        }
        pos += kMidiSetupEntrySize;
    }
}

void SwapNoteData(std::vector<uint8_t>& arrData, size_t noteStart)
{
    size_t pos = noteStart;
    while (pos + 4 <= arrData.size())
    {
        uint8_t key = arrData[pos + 2];
        uint8_t vel = arrData[pos + 3];

        SwapU16At(arrData, pos); // time (u16)

        if (key == 0xFF && vel == 0xFF)
        {
            // End of pattern marker
            break;
        }

        if ((key & 0x80) != 0 || (key | vel) == 0)
        {
            // Control change / program change / nop (4 bytes)
            pos += 4;
        }
        else
        {
            // Note event (6 bytes): time (2) + key (1) + vel (1) + length (2)
            if (pos + 6 > arrData.size())
            {
                break;
            }
            SwapU16At(arrData, pos + 4); // length (u16)
            pos += 6;
        }
    }
}

void SwapArrData(std::vector<uint8_t>& arrData, bool isSourceBigEndian = true)
{
    if (arrData.size() < kArrHeaderSize)
    {
        return;
    }

    auto readU32 = [&](size_t offset) {
        return ReadU32At(arrData, offset, isSourceBigEndian);
    };

    uint32_t tTab   = readU32(0x0);
    uint32_t pTab   = readU32(0x4);
    uint32_t tmTab  = readU32(0x8);
    uint32_t mTrack = readU32(0xC);

    SwapU32At(arrData, 0x0);  // tTab
    SwapU32At(arrData, 0x4);  // pTab
    SwapU32At(arrData, 0x8);  // tmTab
    SwapU32At(arrData, 0xC);  // mTrack
    SwapU32At(arrData, 0x10); // info

    for (size_t i = 0; i < 16; ++i)
    {
        SwapU32At(arrData, 0x14 + i * 4); // loopPoint[i]
    }

    SwapU32At(arrData, 0x54); // tsTab

    if (tTab != 0)
    {
        std::vector<uint32_t> trackOffs;
        for (size_t i = 0; i < kTrackTabEntryCount; ++i)
        {
            size_t entryPos = tTab + i * 4;
            if (entryPos + 4 > arrData.size())
            {
                break;
            }

            uint32_t off;
            if (entryPos < kArrHeaderSize)
            {
                off = ReadU32At(arrData, entryPos, !isSourceBigEndian);
            }
            else
            {
                off = readU32(entryPos);
                if (off != 0 && off >= arrData.size())
                {
                    trackOffs.push_back(0);
                    continue;
                }
                SwapU32At(arrData, entryPos);
            }
            trackOffs.push_back(off);
        }
        std::unordered_set<size_t> visitedEntries;
        for (uint32_t off : trackOffs)
        {
            if (off != 0)
            {
                SwapTEntryChain(arrData, off, visitedEntries, isSourceBigEndian);
            }
        }
    }

    if (pTab != 0)
    {
        std::vector<uint32_t> patternOffs;
        std::unordered_set<uint32_t> visitedPatternOffs;
        uint32_t tableLimit = static_cast<uint32_t>(arrData.size());

        for (size_t i = 0; pTab + (i + 1) * 4 <= tableLimit; ++i)
        {
            size_t entryPos = pTab + i * 4;
            uint32_t off = readU32(entryPos);
            if (off == 0)
            {
                SwapU32At(arrData, entryPos);
                continue;
            }
            if (off < entryPos + 4 || off + 12 > arrData.size())
            {
                break;
            }
            if (off < tableLimit)
            {
                tableLimit = off;
            }
            SwapU32At(arrData, entryPos);
            if (visitedPatternOffs.insert(off).second)
            {
                patternOffs.push_back(off);
            }
        }
        for (uint32_t off : patternOffs)
        {
            if (off + 12 <= arrData.size())
            {
                SwapU32At(arrData, off + 0x0); // headerLen
                SwapU32At(arrData, off + 0x4); // pitchBend
                SwapU32At(arrData, off + 0x8); // modulation
                SwapNoteData(arrData, off + 0xC);
            }
        }
    }

    (void)tmTab;

    if (mTrack != 0 && mTrack < arrData.size())
    {
        size_t mEnd = (pTab != 0 && pTab > mTrack && pTab <= arrData.size()) ? pTab : arrData.size();
        for (size_t pos = mTrack; pos + 8 <= mEnd; pos += 8)
        {
            SwapU32At(arrData, pos + 0x0);
            SwapU32At(arrData, pos + 0x4);
        }
    }
}

std::vector<MsmSdirSample> ReadSdirEntries(
    esfa::binary::Reader& reader,
    uint32_t sdirAbsOffset,
    uint16_t& outSentinelRefCount)
{
    std::vector<MsmSdirSample> samples;
    outSentinelRefCount = 0xFFFF;

    reader.Seek(sdirAbsOffset, esfa::stream::SeekOffsetType::Start);

    while (true)
    {
        MsmSdirEntry entry;
        entry.sampleId       = reader.ReadUInt16();
        entry.referenceCount = reader.ReadUInt16();

        if (entry.sampleId == 0xFFFF)
        {
            outSentinelRefCount = entry.referenceCount;
            break; // sentinel. end of list
        }

        entry.sampleOffset      = reader.ReadUInt32();
        entry.runtimeAddress    = reader.ReadUInt32();
        entry.info              = reader.ReadUInt32();
        entry.numSamplesAndFmt  = reader.ReadUInt32();
        entry.loopStartSample   = reader.ReadUInt32();
        entry.loopLengthSamples = reader.ReadUInt32();
        entry.adpcmParmOffset   = reader.ReadUInt32();

        MsmAdpcmCoefs coefs{};
        if (entry.adpcmParmOffset != 0)
        {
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
    const std::vector<MsmSdirSample>& samples,
    uint16_t sentinelRefCount = 0xFFFF)
{
    uint32_t entryCursor = sdirAbsOffset;
    for (const auto& sample : samples)
    {
        writer.Seek(static_cast<int64_t>(entryCursor), esfa::stream::SeekOffsetType::Start);

        writer.Write(sample.entry.sampleId);
        writer.Write(sample.entry.referenceCount);
        writer.Write(sample.entry.sampleOffset);
        writer.Write(sample.entry.runtimeAddress);
        writer.Write(sample.entry.info);
        writer.Write(sample.entry.numSamplesAndFmt);
        writer.Write(sample.entry.loopStartSample);
        writer.Write(sample.entry.loopLengthSamples);
        writer.Write(sample.entry.adpcmParmOffset);

        if (sample.entry.adpcmParmOffset != 0)
        {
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
        }

        entryCursor += static_cast<uint32_t>(kSdirEntrySize);
    }

    // Terminator sentinel.
    writer.Seek(static_cast<int64_t>(entryCursor), esfa::stream::SeekOffsetType::Start);
    writer.Write(static_cast<uint16_t>(0xFFFF));
    writer.Write(sentinelRefCount);
}

int32_t GetSongGroupIndex(const MsmSequenceDirEntry& entry)
{
    return static_cast<int32_t>(entry.songGroup);
}

void SwapArrEntry(
    std::vector<uint8_t>& sngData,
    const MsmSequenceDirEntry& entry,
    std::unordered_set<uint64_t>& swappedRanges)
{
    if (entry.songOffset >= sngData.size() || entry.songOffset + kArrHeaderSize > sngData.size())
    {
        return;
    }

    uint64_t rangeKey = (static_cast<uint64_t>(entry.songOffset) << 32) | static_cast<uint64_t>(entry.songSize);
    if (!swappedRanges.insert(rangeKey).second)
    {
        return;
    }

    size_t clampedSize = std::min(static_cast<size_t>(entry.songSize), sngData.size() - entry.songOffset);
    std::vector<uint8_t> arrView(
        sngData.begin() + entry.songOffset,
        sngData.begin() + entry.songOffset + clampedSize);
    SwapArrData(arrView, true);
    std::copy(arrView.begin(), arrView.end(), sngData.begin() + entry.songOffset);
}

MsmGroup ReadGroup(
    esfa::binary::Reader& reader,
    uint32_t chunk5Offset,
    uint32_t chunk6Offset,
    size_t groupIndex,
    const MsmGroupDirEntry& dirEntry,
    const std::vector<MsmSequenceDirEntry>& sequenceDirectory)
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

    bool isSourceBigEndian = (reader.GetEndianness() == esfa::bit::Endianness::Big);

    if (isSourceBigEndian)
    {
        SwapPoolData(group.poolData, true);
        SwapProjData(group.projData, true);

        std::unordered_set<uint64_t> swappedRanges;
        for (const auto& seqEntry : sequenceDirectory)
        {
            if (GetSongGroupIndex(seqEntry) == static_cast<int32_t>(groupIndex))
            {
                SwapArrEntry(group.sngData, seqEntry, swappedRanges);
            }
        }
    }

    group.sdirSamples = ReadSdirEntries(reader, bankAbsOffset + group.header.sdirOffset, group.sdirSentinelReferenceCount);

    uint32_t sampAbsOffset = chunk6Offset + dirEntry.sampDataOffset;
    group.sampData = ReadRawBlob(reader, sampAbsOffset, dirEntry.sampDataSize);

    if (isSourceBigEndian)
    {
        for (const auto& sample : group.sdirSamples)
        {
            uint32_t fmt = sample.entry.numSamplesAndFmt >> 24;
            if (fmt == 2 || fmt == 6)
            {
                uint32_t numSamples = sample.entry.numSamplesAndFmt & 0xFFFFFF;
                size_t sampleStart = sample.entry.sampleOffset;
                size_t sampleBytes = static_cast<size_t>(numSamples) * 2;
                size_t sampleEnd = std::min(sampleStart + sampleBytes, group.sampData.size());
                for (size_t pos = sampleStart; pos + 2 <= sampleEnd; pos += 2)
                {
                    SwapU16At(group.sampData, pos);
                }
            }
        }
    }

    return group;
}

void WriteMacroPayload(esfa::binary::Writer& writer, uint32_t absOffset, const std::vector<uint8_t>& poolData, size_t payloadStart, size_t payloadEnd)
{
    size_t pos = payloadStart;
    while (pos + kMstepSize <= payloadEnd && pos + kMstepSize <= poolData.size())
    {
        uint32_t para0 = ReadU32At(poolData, pos, false);
        uint32_t para1 = ReadU32At(poolData, pos + 4, false);
        writer.Seek(static_cast<int64_t>(absOffset + pos), esfa::stream::SeekOffsetType::Start);
        writer.Write(para0);
        writer.Write(para1);
        if ((para0 & 0x7fu) == 0)
        {
            break;
        }
        pos += kMstepSize;
    }
}

void WriteKeymapPayload(esfa::binary::Writer& writer, uint32_t absOffset, const std::vector<uint8_t>& poolData, size_t payloadStart, size_t payloadEnd)
{
    size_t pos = payloadStart;
    while (pos + kKeymapEntrySize <= payloadEnd && pos + kKeymapEntrySize <= poolData.size())
    {
        uint16_t id = ReadU16At(poolData, pos + 0x0, false);
        int16_t prioOffset = static_cast<int16_t>(ReadU16At(poolData, pos + 0x4, false));
        writer.Seek(static_cast<int64_t>(absOffset + pos + 0x0), esfa::stream::SeekOffsetType::Start);
        writer.Write(id);
        writer.Seek(static_cast<int64_t>(absOffset + pos + 0x4), esfa::stream::SeekOffsetType::Start);
        writer.Write(prioOffset);
        pos += kKeymapEntrySize;
    }
}

void WriteLayerPayload(esfa::binary::Writer& writer, uint32_t absOffset, const std::vector<uint8_t>& poolData, size_t payloadStart, size_t payloadEnd)
{
    if (payloadStart + 4 > poolData.size() || payloadStart + 4 > payloadEnd)
    {
        return;
    }

    uint32_t num = ReadU32At(poolData, payloadStart, false);
    writer.Seek(static_cast<int64_t>(absOffset + payloadStart), esfa::stream::SeekOffsetType::Start);
    writer.Write(num);

    size_t pos = payloadStart + 4;
    for (uint32_t i = 0; i < num && pos + kLayerEntrySize <= payloadEnd &&
                         pos + kLayerEntrySize <= poolData.size();
         ++i)
    {
        uint16_t id = ReadU16At(poolData, pos + 0x0, false);
        int16_t prioOffset = static_cast<int16_t>(ReadU16At(poolData, pos + 0x6, false));
        writer.Seek(static_cast<int64_t>(absOffset + pos + 0x0), esfa::stream::SeekOffsetType::Start);
        writer.Write(id);
        writer.Seek(static_cast<int64_t>(absOffset + pos + 0x6), esfa::stream::SeekOffsetType::Start);
        writer.Write(prioOffset);
        pos += kLayerEntrySize;
    }
}

void WriteMemDataChain(esfa::binary::Writer& writer, uint32_t absOffset, const std::vector<uint8_t>& poolData, size_t chainStart, PoolChainKind kind)
{
    size_t node = chainStart;
    uint32_t guard = 0;

    while (node + 4 <= poolData.size() && guard++ < 4096)
    {
        uint32_t nextOff = ReadU32At(poolData, node + 0x0, false);
        writer.Seek(static_cast<int64_t>(absOffset + node + 0x0), esfa::stream::SeekOffsetType::Start);
        writer.Write(nextOff);

        if (nextOff == 0xFFFFFFFF)
        {
            break;
        }

        if (node + kMemDataHeaderSize > poolData.size())
        {
            break;
        }

        uint16_t id = ReadU16At(poolData, node + 0x4, false);
        writer.Seek(static_cast<int64_t>(absOffset + node + 0x4), esfa::stream::SeekOffsetType::Start);
        writer.Write(id);

        size_t payloadStart = node + kMemDataHeaderSize;
        size_t payloadEnd   = node + nextOff;
        if (payloadEnd > poolData.size())
        {
            payloadEnd = poolData.size();
        }

        switch (kind)
        {
        case PoolChainKind::Macro:
            WriteMacroPayload(writer, absOffset, poolData, payloadStart, payloadEnd);
            break;
        case PoolChainKind::Keymap:
            WriteKeymapPayload(writer, absOffset, poolData, payloadStart, payloadEnd);
            break;
        case PoolChainKind::Layer:
            WriteLayerPayload(writer, absOffset, poolData, payloadStart, payloadEnd);
            break;
        case PoolChainKind::Curve:
            break;
        }

        node += nextOff;
    }
}

void WritePoolData(esfa::binary::Writer& writer, uint32_t absOffset, const std::vector<uint8_t>& poolData)
{
    if (poolData.empty())
    {
        return;
    }

    WriteRawBlob(writer, absOffset, poolData);

    if (poolData.size() < kPoolDataHeaderSize)
    {
        return;
    }

    uint32_t macroOff  = ReadU32At(poolData, 0x0, false);
    uint32_t curveOff  = ReadU32At(poolData, 0x4, false);
    uint32_t keymapOff = ReadU32At(poolData, 0x8, false);
    uint32_t layerOff  = ReadU32At(poolData, 0xC, false);

    writer.Seek(static_cast<int64_t>(absOffset + 0x0), esfa::stream::SeekOffsetType::Start);
    writer.Write(macroOff);
    writer.Write(curveOff);
    writer.Write(keymapOff);
    writer.Write(layerOff);

    if (macroOff != 0 && macroOff < poolData.size())
    {
        WriteMemDataChain(writer, absOffset, poolData, macroOff, PoolChainKind::Macro);
    }
    if (curveOff != 0 && curveOff < poolData.size())
    {
        WriteMemDataChain(writer, absOffset, poolData, curveOff, PoolChainKind::Curve);
    }
    if (keymapOff != 0 && keymapOff < poolData.size())
    {
        WriteMemDataChain(writer, absOffset, poolData, keymapOff, PoolChainKind::Keymap);
    }
    if (layerOff != 0 && layerOff < poolData.size())
    {
        WriteMemDataChain(writer, absOffset, poolData, layerOff, PoolChainKind::Layer);
    }
}

void WriteIdRefList(esfa::binary::Writer& writer, uint32_t absOffset, const std::vector<uint8_t>& data, size_t listStart)
{
    size_t pos = listStart;
    uint32_t guard = 0;

    while (pos + 2 <= data.size() && guard++ < 65536)
    {
        uint16_t entry = ReadU16At(data, pos, false);
        writer.Seek(static_cast<int64_t>(absOffset + pos), esfa::stream::SeekOffsetType::Start);
        writer.Write(entry);

        if (entry == 0xFFFF)
        {
            break;
        }

        bool isRange = (entry & 0x8000) != 0;
        pos += 2;

        if (isRange)
        {
            if (pos + 2 > data.size())
            {
                break;
            }
            uint16_t rangeEnd = ReadU16At(data, pos, false);
            writer.Seek(static_cast<int64_t>(absOffset + pos), esfa::stream::SeekOffsetType::Start);
            writer.Write(rangeEnd);
            pos += 2;
        }
    }
}

void WriteFxData(esfa::binary::Writer& writer, uint32_t absOffset, const std::vector<uint8_t>& projData, size_t fxDataOffset)
{
    if (fxDataOffset + kFxDataHeaderSize > projData.size())
    {
        return;
    }

    uint16_t num = ReadU16At(projData, fxDataOffset, false);
    writer.Seek(static_cast<int64_t>(absOffset + fxDataOffset + 0x0), esfa::stream::SeekOffsetType::Start);
    writer.Write(num);

    size_t tab = fxDataOffset + kFxDataHeaderSize;
    for (uint16_t i = 0; i < num && tab + kFxTabEntrySize <= projData.size(); ++i)
    {
        uint16_t id = ReadU16At(projData, tab + 0x0, false);
        uint16_t macro = ReadU16At(projData, tab + 0x2, false);
        writer.Seek(static_cast<int64_t>(absOffset + tab + 0x0), esfa::stream::SeekOffsetType::Start);
        writer.Write(id);
        writer.Write(macro);
        tab += kFxTabEntrySize;
    }
}

void WriteProjMidiSetup(esfa::binary::Writer& writer, uint32_t absOffset, const std::vector<uint8_t>& projData, size_t start)
{
    size_t pos = start;
    while (pos + kMidiSetupHeaderSize <= projData.size())
    {
        uint16_t songId = ReadU16At(projData, pos, false);
        writer.Seek(static_cast<int64_t>(absOffset + pos), esfa::stream::SeekOffsetType::Start);
        writer.Write(songId);
        if (songId == 0xFFFF)
        {
            break;
        }
        pos += kMidiSetupEntrySize;
    }
}

void WritePageTable(esfa::binary::Writer& writer, uint32_t absOffset, const std::vector<uint8_t>& projData, size_t pageOff)
{
    if (pageOff == 0 || pageOff >= projData.size())
    {
        return;
    }

    size_t pos = pageOff;
    uint32_t guard = 0;
    while (pos + 6 <= projData.size() && guard++ < 256)
    {
        if (projData[pos + 4] == 0xFF)
        {
            break;
        }
        uint16_t macro = ReadU16At(projData, pos, false);
        writer.Seek(static_cast<int64_t>(absOffset + pos), esfa::stream::SeekOffsetType::Start);
        writer.Write(macro);
        pos += 6;
    }
}

void WriteProjData(esfa::binary::Writer& writer, uint32_t absOffset, const std::vector<uint8_t>& projData)
{
    if (projData.empty())
    {
        return;
    }

    WriteRawBlob(writer, absOffset, projData);

    size_t node = 0;
    uint32_t guard = 0;

    auto readU32 = [&](size_t offset) {
        return ReadU32At(projData, offset, false);
    };

    while (node + kGroupDataNodeSize <= projData.size() && guard++ < 4096)
    {
        uint32_t nextOff    = readU32(node + 0x0);
        uint16_t id         = ReadU16At(projData, node + 0x4, false);
        uint16_t type       = ReadU16At(projData, node + 0x6, false);
        uint32_t macroOff   = readU32(node + 0x8);
        uint32_t sampleOff  = readU32(node + 0xC);
        uint32_t curveOff   = readU32(node + 0x10);
        uint32_t keymapOff  = readU32(node + 0x14);
        uint32_t layerOff   = readU32(node + 0x18);
        uint32_t unionFirst = readU32(node + 0x1C);

        writer.Seek(static_cast<int64_t>(absOffset + node + 0x0), esfa::stream::SeekOffsetType::Start);
        writer.Write(nextOff);
        writer.Write(id);
        writer.Write(type);
        writer.Write(macroOff);
        writer.Write(sampleOff);
        writer.Write(curveOff);
        writer.Write(keymapOff);
        writer.Write(layerOff);

        if (type == 0)
        {
            uint32_t normpageOff  = unionFirst;
            uint32_t drumpageOff  = readU32(node + 0x20);
            uint32_t midiSetupOff = readU32(node + 0x24);

            writer.Write(normpageOff);
            writer.Write(drumpageOff);
            writer.Write(midiSetupOff);

            if (midiSetupOff != 0 && midiSetupOff < projData.size())
            {
                WriteProjMidiSetup(writer, absOffset, projData, midiSetupOff);
            }
            if (normpageOff != 0 && normpageOff < projData.size())
            {
                WritePageTable(writer, absOffset, projData, normpageOff);
            }
            if (drumpageOff != 0 && drumpageOff < projData.size())
            {
                WritePageTable(writer, absOffset, projData, drumpageOff);
            }
        }
        else
        {
            writer.Write(unionFirst);
            if (unionFirst != 0 && unionFirst < projData.size())
            {
                WriteFxData(writer, absOffset, projData, unionFirst);
            }
        }

        for (uint32_t off : {macroOff, sampleOff, curveOff, keymapOff, layerOff})
        {
            if (off != 0)
            {
                WriteIdRefList(writer, absOffset, projData, off);
            }
        }

        if (nextOff == 0xFFFFFFFF)
        {
            break;
        }
        node = nextOff;
    }
}

void WriteTEntryChain(esfa::binary::Writer& writer, uint32_t absOffset, const std::vector<uint8_t>& arrData, size_t start, std::unordered_set<size_t>& visited)
{
    size_t pos = start;
    while (pos + kTEntrySize <= arrData.size())
    {
        if (!visited.insert(pos).second)
        {
            break;
        }

        uint32_t time = ReadU32At(arrData, pos + 0x0, false);
        uint16_t pattern = ReadU16At(arrData, pos + 0x8, false);

        writer.Seek(static_cast<int64_t>(absOffset + pos + 0x0), esfa::stream::SeekOffsetType::Start);
        writer.Write(time);
        writer.Seek(static_cast<int64_t>(absOffset + pos + 0x8), esfa::stream::SeekOffsetType::Start);
        writer.Write(pattern);

        if (pattern == 0xFFFE)
        {
            uint16_t loopTarget = ReadU16At(arrData, pos + 0xA, false);
            writer.Write(loopTarget);
            break;
        }
        if (pattern == 0xFFFF)
        {
            break;
        }
        pos += kTEntrySize;
    }
}

void WriteNoteData(esfa::binary::Writer& writer, uint32_t absOffset, const std::vector<uint8_t>& arrData, size_t noteStart)
{
    size_t pos = noteStart;
    while (pos + 4 <= arrData.size())
    {
        uint16_t time = ReadU16At(arrData, pos, false);
        uint8_t key = arrData[pos + 2];
        uint8_t vel = arrData[pos + 3];

        writer.Seek(static_cast<int64_t>(absOffset + pos), esfa::stream::SeekOffsetType::Start);
        writer.Write(time);

        if (key == 0xFF && vel == 0xFF)
        {
            break;
        }

        if ((key & 0x80) != 0 || (key | vel) == 0)
        {
            pos += 4;
        }
        else
        {
            if (pos + 6 > arrData.size())
            {
                break;
            }
            uint16_t length = ReadU16At(arrData, pos + 4, false);
            writer.Seek(static_cast<int64_t>(absOffset + pos + 4), esfa::stream::SeekOffsetType::Start);
            writer.Write(length);
            pos += 6;
        }
    }
}

void WriteSingleArr(esfa::binary::Writer& writer, uint32_t absOffset, const std::vector<uint8_t>& sngData, size_t sngOffset, size_t sngSize)
{
    if (sngOffset + kArrHeaderSize > sngData.size())
    {
        return;
    }

    size_t arrSize = std::min(sngSize, sngData.size() - sngOffset);
    std::vector<uint8_t> arrData(sngData.begin() + sngOffset, sngData.begin() + sngOffset + arrSize);

    auto readU32 = [&](size_t offset) {
        return ReadU32At(arrData, offset, false);
    };

    uint32_t tTab   = readU32(0x0);
    uint32_t pTab   = readU32(0x4);
    uint32_t tmTab  = readU32(0x8);
    uint32_t mTrack = readU32(0xC);
    uint32_t info   = readU32(0x10);

    uint32_t arrAbs = absOffset + static_cast<uint32_t>(sngOffset);
    writer.Seek(static_cast<int64_t>(arrAbs), esfa::stream::SeekOffsetType::Start);
    writer.Write(tTab);
    writer.Write(pTab);
    writer.Write(tmTab);
    writer.Write(mTrack);
    writer.Write(info);

    for (size_t i = 0; i < 16; ++i)
    {
        uint32_t loopPt = readU32(0x14 + i * 4);
        writer.Write(loopPt);
    }

    uint32_t tsTab = readU32(0x54);
    writer.Write(tsTab);

    if (tTab != 0)
    {
        std::vector<uint32_t> trackOffs;
        for (size_t i = 0; i < kTrackTabEntryCount; ++i)
        {
            size_t entryPos = tTab + i * 4;
            if (entryPos + 4 > arrData.size())
            {
                break;
            }

            uint32_t off = readU32(entryPos);
            writer.Seek(static_cast<int64_t>(arrAbs + entryPos), esfa::stream::SeekOffsetType::Start);
            writer.Write(off);
            trackOffs.push_back(off);
        }
        std::unordered_set<size_t> visitedEntries;
        for (uint32_t off : trackOffs)
        {
            if (off != 0 && off < arrData.size())
            {
                WriteTEntryChain(writer, arrAbs, arrData, off, visitedEntries);
            }
        }
    }

    if (pTab != 0)
    {
        std::vector<uint32_t> patternOffs;
        std::unordered_set<uint32_t> visitedPatternOffs;
        uint32_t tableLimit = static_cast<uint32_t>(arrData.size());

        for (size_t i = 0; pTab + (i + 1) * 4 <= tableLimit; ++i)
        {
            size_t entryPos = pTab + i * 4;
            uint32_t off = readU32(entryPos);
            writer.Seek(static_cast<int64_t>(arrAbs + entryPos), esfa::stream::SeekOffsetType::Start);
            writer.Write(off);

            if (off == 0)
            {
                continue;
            }
            if (off < entryPos + 4 || off + 12 > arrData.size())
            {
                break;
            }
            if (off < tableLimit)
            {
                tableLimit = off;
            }
            if (visitedPatternOffs.insert(off).second)
            {
                patternOffs.push_back(off);
            }
        }
        for (uint32_t off : patternOffs)
        {
            if (off + 12 <= arrData.size())
            {
                uint32_t headerLen  = readU32(off + 0x0);
                uint32_t pitchBend  = readU32(off + 0x4);
                uint32_t modulation = readU32(off + 0x8);
                writer.Seek(static_cast<int64_t>(arrAbs + off + 0x0), esfa::stream::SeekOffsetType::Start);
                writer.Write(headerLen);
                writer.Write(pitchBend);
                writer.Write(modulation);
                WriteNoteData(writer, arrAbs, arrData, off + 0xC);
            }
        }
    }

    (void)tmTab;

    if (mTrack != 0 && mTrack < arrData.size())
    {
        size_t mEnd = (pTab != 0 && pTab > mTrack && pTab <= arrData.size()) ? pTab : arrData.size();
        for (size_t pos = mTrack; pos + 8 <= mEnd; pos += 8)
        {
            uint32_t m0 = readU32(pos + 0x0);
            uint32_t m1 = readU32(pos + 0x4);
            writer.Seek(static_cast<int64_t>(arrAbs + pos + 0x0), esfa::stream::SeekOffsetType::Start);
            writer.Write(m0);
            writer.Write(m1);
        }
    }
}

void WriteArrData(
    esfa::binary::Writer& writer,
    uint32_t absOffset,
    const std::vector<uint8_t>& sngData,
    const std::vector<MsmSequenceDirEntry>& sequenceDirectory,
    size_t groupIndex)
{
    if (sngData.empty())
    {
        return;
    }

    WriteRawBlob(writer, absOffset, sngData);

    std::unordered_set<uint64_t> writtenRanges;
    for (const auto& seqEntry : sequenceDirectory)
    {
        if (GetSongGroupIndex(seqEntry) == static_cast<int32_t>(groupIndex) &&
            seqEntry.songOffset < sngData.size() &&
            seqEntry.songOffset + kArrHeaderSize <= sngData.size())
        {
            uint64_t rangeKey = (static_cast<uint64_t>(seqEntry.songOffset) << 32) | static_cast<uint64_t>(seqEntry.songSize);
            if (writtenRanges.insert(rangeKey).second)
            {
                WriteSingleArr(writer, absOffset, sngData, seqEntry.songOffset, seqEntry.songSize);
            }
        }
    }
}

void WriteSampData(esfa::binary::Writer& writer, uint32_t absOffset, const std::vector<uint8_t>& sampData, const std::vector<MsmSdirSample>& sdirSamples)
{
    if (sampData.empty())
    {
        return;
    }

    WriteRawBlob(writer, absOffset, sampData);

    for (const auto& sample : sdirSamples)
    {
        uint32_t fmt = sample.entry.numSamplesAndFmt >> 24;
        if (fmt == 2 || fmt == 6)
        {
            uint32_t numSamples = sample.entry.numSamplesAndFmt & 0xFFFFFF;
            size_t sampleStart = sample.entry.sampleOffset;
            size_t sampleBytes = static_cast<size_t>(numSamples) * 2;
            size_t sampleEnd = std::min(sampleStart + sampleBytes, sampData.size());
            for (size_t pos = sampleStart; pos + 2 <= sampleEnd; pos += 2)
            {
                int16_t val = static_cast<int16_t>(ReadU16At(sampData, pos, false));
                writer.Seek(static_cast<int64_t>(absOffset + pos), esfa::stream::SeekOffsetType::Start);
                writer.Write(val);
            }
        }
    }
}

void WriteGroup(
    esfa::binary::Writer& writer,
    uint32_t chunk5Offset,
    uint32_t chunk6Offset,
    size_t groupIndex,
    const MsmGroupDirEntry& dirEntry,
    const MsmGroup& group,
    const std::vector<MsmSequenceDirEntry>& sequenceDirectory)
{
    uint32_t bankAbsOffset = chunk5Offset + dirEntry.bankOffset;

    writer.Seek(static_cast<int64_t>(bankAbsOffset), esfa::stream::SeekOffsetType::Start);
    writer.Write(group.header.poolOffset);
    writer.Write(group.header.projOffset);
    writer.Write(group.header.sdirOffset);
    writer.Write(group.header.sngBaseOffset);

    WritePoolData(writer, bankAbsOffset + group.header.poolOffset, group.poolData);
    WriteProjData(writer, bankAbsOffset + group.header.projOffset, group.projData);
    WriteSdirEntries(writer, bankAbsOffset + group.header.sdirOffset, group.sdirSamples, group.sdirSentinelReferenceCount);
    WriteArrData(writer, bankAbsOffset + group.header.sngBaseOffset, group.sngData, sequenceDirectory, groupIndex);

    uint32_t sampAbsOffset = chunk6Offset + dirEntry.sampDataOffset;
    WriteSampData(writer, sampAbsOffset, group.sampData, group.sdirSamples);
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
    msm->fileSize  = reader.ReadUInt32();
    msm->reserved0 = reader.ReadUInt32();

    for (size_t i = 0; i < MsmContainer::kChunkCount; ++i)
    {
        msm->chunkOffsets[i] = reader.ReadUInt32();
        msm->chunkSizes[i]   = reader.ReadUInt32();
    }

    reader.Read(reinterpret_cast<char*>(msm->headerPadding.data()),
                static_cast<int32_t>(msm->headerPadding.size()));

    // Chunk 0: MSM_INFO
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

    // Chunk 1: MSM_AUXPARAM[]
    size_t auxCount = msm->chunkSizes[1] / kAuxParamEntrySize;
    msm->auxParams.resize(auxCount);
    for (size_t i = 0; i < auxCount; ++i)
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
                aux.revStd.crosstalk     = reader.ReadSingle();
                consumed = 4 * 7;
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

        size_t tailSize = MsmAuxParam::kUnionSize - consumed;
        aux.unionTail.resize(tailSize);
        if (tailSize > 0)
        {
            reader.Read(reinterpret_cast<char*>(aux.unionTail.data()),
                        static_cast<int32_t>(aux.unionTail.size()));
        }
    }

    // Chunk 4: MSM_SE entries
    reader.Seek(msm->chunkOffsets[4], esfa::stream::SeekOffsetType::Start);
    constexpr size_t kSeEntrySize = 16;
    size_t seCount = msm->chunkSizes[4] / kSeEntrySize;
    msm->seEntries.resize(seCount);
    for (size_t i = 0; i < seCount; ++i)
    {
        MsmSeEntry& se = msm->seEntries[i];
        se.gid       = reader.ReadUInt16();
        se.fxId      = reader.ReadUInt16();
        se.vol       = reader.ReadUByte();
        se.pan       = reader.ReadUByte();
        se.pitchBend = reader.ReadUInt16();
        se.span      = reader.ReadUByte();
        se.reverb    = reader.ReadUByte();
        se.chorus    = reader.ReadUByte();
        se.emitterF  = reader.ReadUByte();
        se.component = reader.ReadUByte();
        reader.Read(reinterpret_cast<char*>(se.padding.data()), static_cast<int32_t>(se.padding.size()));
    }
    msm->chunk4Raw = ReadRawBlob(reader, msm->chunkOffsets[4], msm->chunkSizes[4]);
    if (reader.GetEndianness() == esfa::bit::Endianness::Big)
    {
        constexpr size_t kSeEntryStride = 16;
        for (size_t i = 0; i + kSeEntryStride <= msm->chunk4Raw.size(); i += kSeEntryStride)
        {
            SwapU16At(msm->chunk4Raw, i + 0x0); // gid
            SwapU16At(msm->chunk4Raw, i + 0x2); // fxId
            SwapU16At(msm->chunk4Raw, i + 0x6); // pitchBend
        }
    }

    // Chunks 5 and 6 backing data
    msm->chunk5Backing = ReadRawBlob(reader, msm->chunkOffsets[5], msm->chunkSizes[5]);
    msm->chunk6Backing = ReadRawBlob(reader, msm->chunkOffsets[6], msm->chunkSizes[6]);

    // Chunk 7: dummy music ARR data
    msm->chunk7Raw = ReadRawBlob(reader, msm->chunkOffsets[7], msm->chunkSizes[7]);
    size_t chunk7Count = msm->chunkSizes[7] / sizeof(uint16_t);
    msm->chunk7Entries.resize(chunk7Count);
    for (size_t i = 0; i < chunk7Count; ++i)
    {
        msm->chunk7Entries[i] = ReadU16At(msm->chunk7Raw, i * 2, reader.GetEndianness() == esfa::bit::Endianness::Big);
    }

    // Chunk 8: auxiliary sequence metadata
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
        entry.stackNo        = reader.ReadByte();
        entry.subGrpId       = reader.ReadByte();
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
        entry.soundGroupId = reader.ReadUInt16();
        entry.songId       = reader.ReadUInt16();
        entry.songOffset   = reader.ReadUInt32();
        entry.songSize     = reader.ReadUInt32();
        entry.songGroup    = reader.ReadByte();
        entry.volume       = reader.ReadByte();
        reader.Read(reinterpret_cast<char*>(entry.padding.data()),
                    static_cast<int32_t>(entry.padding.size()));
    }

    // Normalize Chunk 7 ARR entries when parsing Big-Endian source
    if (reader.GetEndianness() == esfa::bit::Endianness::Big)
    {
        std::unordered_set<uint64_t> swappedRanges;
        for (const auto& seqEntry : msm->sequenceDirectory)
        {
            if (GetSongGroupIndex(seqEntry) < 0)
            {
                SwapArrEntry(msm->chunk7Raw, seqEntry, swappedRanges);
            }
        }
    }

    // Each real group (bankSize != 0) has a valid group header at bankOffset.
    msm->groups.resize(groupCount);
    for (size_t i = 0; i < groupCount; ++i)
    {
        if (msm->groupDirectory[i].bankSize > 0)
        {
            msm->groups[i] = ReadGroup(
                reader, msm->chunkOffsets[5], msm->chunkOffsets[6], i,
                msm->groupDirectory[i], msm->sequenceDirectory);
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
    uint32_t outFileSize = msm->fileSize;
    if (outFileSize == 0)
    {
        uint64_t len = writer.GetLength();
        if (len > 0)
        {
            outFileSize = static_cast<uint32_t>(len);
        }
    }
    writer.Write(outFileSize);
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
                writer.Write(aux.revStd.crosstalk);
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

    // Chunk 4: MSM_SE entries
    if (!msm->seEntries.empty())
    {
        writer.Seek(msm->chunkOffsets[4], esfa::stream::SeekOffsetType::Start);
        for (const auto& se : msm->seEntries)
        {
            writer.Write(se.gid);
            writer.Write(se.fxId);
            writer.Write(se.vol);
            writer.Write(se.pan);
            writer.Write(se.pitchBend);
            writer.Write(se.span);
            writer.Write(se.reverb);
            writer.Write(se.chorus);
            writer.Write(se.emitterF);
            writer.Write(se.component);
            writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(se.padding.data())), se.padding.size());
        }
    }
    else
    {
        WriteRawBlob(writer, msm->chunkOffsets[4], msm->chunk4Raw);
    }

    // Write chunk 5 and chunk 6 backing buffers first to preserve gaps
    WriteRawBlob(writer, msm->chunkOffsets[5], msm->chunk5Backing);
    WriteRawBlob(writer, msm->chunkOffsets[6], msm->chunk6Backing);

    // Chunk 7: write dummy ARR entries
    if (!msm->chunk7Raw.empty())
    {
        WriteRawBlob(writer, msm->chunkOffsets[7], msm->chunk7Raw);

        std::unordered_set<uint64_t> writtenRanges;
        for (const auto& seqEntry : msm->sequenceDirectory)
        {
            if (GetSongGroupIndex(seqEntry) < 0 &&
                seqEntry.songOffset < msm->chunk7Raw.size() &&
                seqEntry.songOffset + kArrHeaderSize <= msm->chunk7Raw.size())
            {
                uint64_t rangeKey = (static_cast<uint64_t>(seqEntry.songOffset) << 32) | static_cast<uint64_t>(seqEntry.songSize);
                if (writtenRanges.insert(rangeKey).second)
                {
                    WriteSingleArr(writer, msm->chunkOffsets[7], msm->chunk7Raw, seqEntry.songOffset, seqEntry.songSize);
                }
            }
        }
    }

    // Chunk 8: auxiliary sequence metadata
    WriteRawBlob(writer, msm->chunkOffsets[8], msm->chunk8Raw);

    for (size_t i = 0; i < msm->groupDirectory.size(); ++i)
    {
        const MsmGroupDirEntry& entry = msm->groupDirectory[i];

        writer.Seek(
            static_cast<int64_t>(msm->chunkOffsets[2] + i * kGroupDirEntrySize),
            esfa::stream::SeekOffsetType::Start);

        writer.Write(entry.groupId);
        writer.Write(entry.stackNo);
        writer.Write(entry.subGrpId);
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

        writer.Write(entry.soundGroupId);
        writer.Write(entry.songId);
        writer.Write(entry.songOffset);
        writer.Write(entry.songSize);
        writer.Write(entry.songGroup);
        writer.Write(entry.volume);
        writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(entry.padding.data())),
                      entry.padding.size());
    }

    for (size_t i = 0; i < msm->groupDirectory.size(); ++i)
    {
        if (msm->groupDirectory[i].bankSize > 0)
        {
            WriteGroup(
                writer, msm->chunkOffsets[5], msm->chunkOffsets[6], i,
                msm->groupDirectory[i], msm->groups[i], msm->sequenceDirectory);
        }
    }
}

void RegisterMsm(esfa::interface::Registry& registry)
{
    registry.RegisterReader("msm", ParseMsm);
    registry.RegisterWriter("msm", ExportMsm);
}

} // namespace gcesfa::formats
