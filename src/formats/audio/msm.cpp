/**
 * @file msm.cpp
 *
 * Reader/writer for the .msm (GSND) audio container format.
 */

#include <cstring>
#include <unordered_set>

#include "gcesfa/formats/audio/msm.hpp"

#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/interface/registry.hpp"

namespace {

using namespace gcesfa::formats;

constexpr char kMagic[4] = {'G', 'S', 'N', 'D'};

constexpr size_t kGroupDirEntrySize    = 0x20;
constexpr size_t kSequenceDirEntrySize = 0x10;
[[maybe_unused]] constexpr size_t kGroupHeaderSize = 0x10; // 4x u32
constexpr size_t kSdirEntrySize        = 0x20;
[[maybe_unused]] constexpr size_t kAdpcmCoefsSize = 0x28; // 2+1+1+2+2+32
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

uint32_t ReadBeU32(const std::vector<uint8_t>& data, size_t offset)
{
    return (static_cast<uint32_t>(data[offset + 0]) << 24) |
           (static_cast<uint32_t>(data[offset + 1]) << 16) |
           (static_cast<uint32_t>(data[offset + 2]) << 8) |
           static_cast<uint32_t>(data[offset + 3]);
}

uint32_t ReadLeU32(const std::vector<uint8_t>& data, size_t offset)
{
    return static_cast<uint32_t>(data[offset + 0]) |
           (static_cast<uint32_t>(data[offset + 1]) << 8) |
           (static_cast<uint32_t>(data[offset + 2]) << 16) |
           (static_cast<uint32_t>(data[offset + 3]) << 24);
}

void SwapMacroPayload(std::vector<uint8_t>& poolData, size_t payloadStart, size_t payloadEnd)
{
    // MSTEP is two u32s. Opcode is para[0] & 0x7f
    size_t pos = payloadStart;
    while (pos + kMstepSize <= payloadEnd && pos + kMstepSize <= poolData.size())
    {
        uint32_t para0 = ReadBeU32(poolData, pos);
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

void SwapLayerPayload(std::vector<uint8_t>& poolData, size_t payloadStart, size_t payloadEnd)
{
    if (payloadStart + 4 > poolData.size() || payloadStart + 4 > payloadEnd)
    {
        return;
    }

    uint32_t num = ReadBeU32(poolData, payloadStart);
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

void SwapMemDataChain(std::vector<uint8_t>& poolData, size_t chainStart, PoolChainKind kind)
{
    // GetPoolAddr advances with m = (MEM_DATA*)((u8*)m + m->nextOff)
    size_t node = chainStart;
    uint32_t guard = 0;

    while (node + 4 <= poolData.size() && guard++ < 4096)
    {
        uint32_t nextOff = ReadBeU32(poolData, node + 0x0);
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
            SwapMacroPayload(poolData, payloadStart, payloadEnd);
            break;
        case PoolChainKind::Keymap:
            SwapKeymapPayload(poolData, payloadStart, payloadEnd);
            break;
        case PoolChainKind::Layer:
            SwapLayerPayload(poolData, payloadStart, payloadEnd);
            break;
        case PoolChainKind::Curve:
            break;
        }

        node += nextOff;
    }
}

void SwapPoolData(std::vector<uint8_t>& poolData)
{
    if (poolData.size() < kPoolDataHeaderSize)
    {
        return;
    }

    uint32_t macroOff  = ReadBeU32(poolData, 0x0);
    uint32_t curveOff  = ReadBeU32(poolData, 0x4);
    uint32_t keymapOff = ReadBeU32(poolData, 0x8);
    uint32_t layerOff  = ReadBeU32(poolData, 0xC);

    SwapU32At(poolData, 0x0);
    SwapU32At(poolData, 0x4);
    SwapU32At(poolData, 0x8);
    SwapU32At(poolData, 0xC);

    if (macroOff != 0 && macroOff < poolData.size())
    {
        SwapMemDataChain(poolData, macroOff, PoolChainKind::Macro);
    }
    if (curveOff != 0 && curveOff < poolData.size())
    {
        SwapMemDataChain(poolData, curveOff, PoolChainKind::Curve);
    }
    if (keymapOff != 0 && keymapOff < poolData.size())
    {
        SwapMemDataChain(poolData, keymapOff, PoolChainKind::Keymap);
    }
    if (layerOff != 0 && layerOff < poolData.size())
    {
        SwapMemDataChain(poolData, layerOff, PoolChainKind::Layer);
    }
}

// Entries end at 0xFFFF. 0x8000 marks an inclusive range: masked value = start,
// next u16 = end. Otherwise, the entry is a single ID.
void SwapIdRefList(std::vector<uint8_t>& data, size_t listStart)
{
    size_t pos = listStart;
    uint32_t guard = 0;

    while (pos + 2 <= data.size() && guard++ < 65536)
    {
        uint16_t entry = static_cast<uint16_t>((data[pos] << 8) | data[pos + 1]);
        if (entry == 0xFFFF)
        {
            SwapU16At(data, pos); // sentinel is swap-invariant, but keep the pass uniform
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

void SwapFxData(std::vector<uint8_t>& projData, size_t fxDataOffset)
{
    if (fxDataOffset + kFxDataHeaderSize > projData.size())
    {
        return;
    }

    uint16_t num = static_cast<uint16_t>(
        (projData[fxDataOffset] << 8) | projData[fxDataOffset + 1]);

    SwapU16At(projData, fxDataOffset + 0x0); // num
    // reserved (fxDataOffset + 0x2) is padding, order-invariant.

    size_t tab = fxDataOffset + kFxDataHeaderSize;
    for (uint16_t i = 0; i < num && tab + kFxTabEntrySize <= projData.size(); ++i)
    {
        SwapU16At(projData, tab + 0x0); // id
        SwapU16At(projData, tab + 0x2); // macro
        tab += kFxTabEntrySize;
    }
}

void SwapMidiSetup(std::vector<uint8_t>& projData, size_t start);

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

void SwapProjData(std::vector<uint8_t>& projData)
{
    size_t node = 0;
    uint32_t guard = 0;

    while (node + kGroupDataNodeSize <= projData.size() && guard++ < 4096)
    {
        auto readBeU32 = [&](size_t offset) {
            return (static_cast<uint32_t>(projData[offset + 0]) << 24) |
                   (static_cast<uint32_t>(projData[offset + 1]) << 16) |
                   (static_cast<uint32_t>(projData[offset + 2]) << 8) |
                   static_cast<uint32_t>(projData[offset + 3]);
        };

        uint32_t nextOff    = readBeU32(node + 0x0);
        uint32_t macroOff   = readBeU32(node + 0x8);
        uint32_t sampleOff  = readBeU32(node + 0xC);
        uint32_t curveOff   = readBeU32(node + 0x10);
        uint32_t keymapOff  = readBeU32(node + 0x14);
        uint32_t layerOff   = readBeU32(node + 0x18);
        uint32_t unionFirst = readBeU32(node + 0x1C); // fx.tableOff, or song.normpageOff
        uint16_t type =
            static_cast<uint16_t>((projData[node + 0x6] << 8) | projData[node + 0x7]);

        SwapU32At(projData, node + 0x0);  // nextOff
        SwapU16At(projData, node + 0x4);  // id
        SwapU16At(projData, node + 0x6);  // type
        SwapU32At(projData, node + 0x8);  // macroOff
        SwapU32At(projData, node + 0xC);  // sampleOff
        SwapU32At(projData, node + 0x10); // curveOff
        SwapU32At(projData, node + 0x14); // keymapOff
        SwapU32At(projData, node + 0x18); // layerOff

        // FX_DATA table (fx.tableOff for type 1, song.normpageOff for type 0)
        if (type == 0)
        {
            uint32_t normpageOff  = unionFirst;
            uint32_t drumpageOff  = readBeU32(node + 0x20);
            uint32_t midiSetupOff = readBeU32(node + 0x24);
            SwapU32At(projData, node + 0x1C);
            SwapU32At(projData, node + 0x20);
            SwapU32At(projData, node + 0x24);
            if (midiSetupOff != 0 && midiSetupOff < projData.size())
            {
                SwapMidiSetup(projData, midiSetupOff);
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
            // fx: tableOff (only the first u32 of the union is meaningful)
            SwapU32At(projData, node + 0x1C);

            // tableOff is relative to the START of projData
            if (unionFirst != 0 && unionFirst < projData.size())
            {
                SwapFxData(projData, unionFirst);
            }
        }

        // Each non-zero *Off points to a u16 ID list, relative to the START of projData
        for (uint32_t off : {macroOff, sampleOff, curveOff, keymapOff, layerOff})
        {
            if (off != 0)
            {
                SwapIdRefList(projData, off);
            }
        }

        if (nextOff == 0xFFFFFFFF)
        {
            break;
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

void SwapTEntryChain(std::vector<uint8_t>& arrData, size_t start, std::unordered_set<size_t>& visited)
{
    size_t pos = start;
    while (pos + kTEntrySize <= arrData.size())
    {
        if (!visited.insert(pos).second)
        {
            break;
        }

        uint16_t patternBE = static_cast<uint16_t>(
            (static_cast<uint16_t>(arrData[pos + 0x8]) << 8) | arrData[pos + 0x9]);

        SwapU32At(arrData, pos + 0x0); // time
        SwapU16At(arrData, pos + 0x8); // pattern

        if (patternBE == 0xFFFE)
        {
            SwapU16At(arrData, pos + 0xA); // loop target index
            break;
        }
        if (patternBE == 0xFFFF)
        {
            break;
        }
        // transpose (0xA) and velocityAdd (0xB) are single s8 bytes
        pos += kTEntrySize;
    }
}

void SwapMidiSetup(std::vector<uint8_t>& arrData, size_t start)
{
    size_t pos = start;
    while (pos + kMidiSetupHeaderSize <= arrData.size())
    {
        uint16_t songId = static_cast<uint16_t>((arrData[pos] << 8) | arrData[pos + 1]);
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

void SwapArrData(std::vector<uint8_t>& arrData)
{
    if (arrData.size() < kArrHeaderSize)
    {
        return;
    }

    uint32_t tTab   = ReadBeU32(arrData, 0x0);
    uint32_t pTab   = ReadBeU32(arrData, 0x4);
    uint32_t tmTab  = ReadBeU32(arrData, 0x8);
    uint32_t mTrack = ReadBeU32(arrData, 0xC);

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

    // tTab: array of u32 track offsets (0 == no track), relative to arr base.
    //
    // tTab is always 0x18, which is inside the ARR header region
    // [0, kArrHeaderSize=0x58). SwapArrData already byte-swapped loopPoint[]
    // (0x14-0x53) and tsTab (0x54)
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
                // Already byte-swapped by the header processing above
                off = ReadLeU32(arrData, entryPos);
            }
            else
            {
                // Still raw big-endian
                off = ReadBeU32(arrData, entryPos);
                if (off != 0 && off >= arrData.size())
                {
                    // Out-of-bounds: sparse/empty slot, keep scanning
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
                SwapTEntryChain(arrData, off, visitedEntries);
            }
        }
    }

    // pTab: array of u32 pattern offsets. Stop before the table runs into
    // pattern bytes (which starts at the lowest pattern offset).
    if (pTab != 0)
    {
        std::vector<uint32_t> patternOffs;
        std::unordered_set<uint32_t> visitedPatternOffs;
        uint32_t tableLimit = static_cast<uint32_t>(arrData.size());

        for (size_t i = 0; pTab + (i + 1) * 4 <= tableLimit; ++i)
        {
            size_t entryPos = pTab + i * 4;
            uint32_t off = ReadBeU32(arrData, entryPos);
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

    (void)tmTab; // no known consumer

    if (mTrack != 0 && mTrack < arrData.size())
    {
        if (mTrack + 8 <= arrData.size())
        {
            SwapU32At(arrData, mTrack + 0x0);
            SwapU32At(arrData, mTrack + 0x4);
        }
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
        entry.referenceCount = reader.ReadUInt16();

        if (entry.sampleId == 0xFFFF && entry.referenceCount == 0xFFFF)
        {
            break; // sentinel. end of list
        }

        entry.sampleOffset      = reader.ReadUInt32();
        entry.runtimeAddress    = reader.ReadUInt32();
        entry.info              = reader.ReadUInt32();
        entry.numSamplesAndFmt  = reader.ReadUInt32();
        entry.loopStartSample   = reader.ReadUInt32();
        entry.loopLengthSamples = reader.ReadUInt32();
        entry.adpcmParmOffset   = reader.ReadUInt32();

        uint64_t nextEntryPos = sdirAbsOffset; // recomputed below via seek math
        (void)nextEntryPos;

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
    const std::vector<MsmSdirSample>& samples)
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

        // adpcmParmOffset==0 means no coef table (PCM / unused). Writing at
        // offset 0 would clobber the SDIR entry list itself.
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
    writer.Write(static_cast<uint16_t>(0xFFFF));
}

// One group's full chunk-5 (+ chunk-6) payload.

MsmGroup ReadGroup(
    esfa::binary::Reader& reader,
    uint32_t chunk5Offset,
    uint32_t chunk6Offset,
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

    if (reader.GetEndianness() != esfa::bit::Endianness::Native)
    {
        SwapPoolData(group.poolData);
        SwapProjData(group.projData);

        // Swap each ARR individually based on sequence directory
        for (const auto& seqEntry : sequenceDirectory)
        {
            if (seqEntry.soundGroupId == dirEntry.groupId &&
                seqEntry.songOffset < group.sngData.size() &&
                seqEntry.songOffset + 0x58 <= group.sngData.size())
            {
                std::vector<uint8_t> arrView(group.sngData.begin() + seqEntry.songOffset,
                                             group.sngData.begin() + seqEntry.songOffset + std::min(seqEntry.songSize, static_cast<uint32_t>(group.sngData.size() - seqEntry.songOffset)));
                SwapArrData(arrView);
                std::copy(arrView.begin(), arrView.end(), group.sngData.begin() + seqEntry.songOffset);
            }
        }
    }

    group.sdirSamples = ReadSdirEntries(reader, bankAbsOffset + group.header.sdirOffset);

    uint32_t sampAbsOffset = chunk6Offset + dirEntry.sampDataOffset;
    group.sampData = ReadRawBlob(reader, sampAbsOffset, dirEntry.sampDataSize);

    // Swap PCM16 samples (format == 2 or 6) from Big-Endian to host/LE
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
    [[maybe_unused]] uint32_t fileSize = reader.ReadUInt32();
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
    msm->info.voices      = reader.ReadUByte();
    msm->info.music       = reader.ReadUByte();
    msm->info.sfx         = reader.ReadUByte();
    msm->info.grpMax      = reader.ReadUByte();
    msm->info.musMax      = reader.ReadUInt16();
    msm->info.seMax       = reader.ReadUInt16();
    msm->info.musChanMax  = reader.ReadUByte();
    msm->info.stackDepthA = reader.ReadUByte();
    msm->info.stackDepthB = reader.ReadUByte();
    msm->info.surroundF   = reader.ReadUByte();
    reader.Read(reinterpret_cast<char*>(msm->info.unkC.data()),
                static_cast<int32_t>(msm->info.unkC.size()));
    msm->info.auxParamA  = reader.ReadUByte();
    msm->info.auxParamB  = reader.ReadUByte();
    msm->info.minMem       = reader.ReadInt32();
    msm->info.aramSize     = reader.ReadInt32();
    msm->info.grpBufSizeA  = reader.ReadInt32();
    msm->info.grpBufSizeB  = reader.ReadInt32();
    msm->info.dummyMusSize = reader.ReadInt32();
    msm->info.unk24        = reader.ReadInt32();
    msm->info.baseGrpNum  = reader.ReadUByte();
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

        aux.unionTail.resize(MsmAuxParam::kUnionSize - consumed);
        if (!aux.unionTail.empty())
        {
            reader.Read(reinterpret_cast<char*>(aux.unionTail.data()),
                        static_cast<int32_t>(aux.unionTail.size()));
        }
    }

    // Chunk 4: MSM_SE[]
    // Each entry (0x10 bytes):
    //   0x0: gid (u16), 0x2: fxId (u16), 0x4: vol (s8), 0x5: pan (s8),
    //   0x6: pitchBend (s16), 0x8: span (u8), 0x9: reverb (u8),
    //   0xA: chorus (u8), 0xB: emitterF (s8), 0xC: emiComp (s8), 0xD..0xF: pad[3]
    {
        constexpr size_t kSeEntrySize = 16;
        size_t seCount = msm->chunkSizes[4] / kSeEntrySize;
        msm->seEntries.resize(seCount);
        for (size_t i = 0; i < seCount; ++i)
        {
            reader.Seek(
                msm->chunkOffsets[4] + static_cast<uint32_t>(i * kSeEntrySize),
                esfa::stream::SeekOffsetType::Start);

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
            reader.Read(reinterpret_cast<char*>(se.padding.data()),
                        static_cast<int32_t>(se.padding.size()));
        }
        msm->chunk4Raw = ReadRawBlob(reader, msm->chunkOffsets[4], msm->chunkSizes[4]);
    }

    // Chunk 7: unknown structure, appears to be two 80-entry tables (2 x u16 per entry)
    // First table has sparse small offsets, second table has mixed data
    msm->chunk7Raw = ReadRawBlob(reader, msm->chunkOffsets[7], msm->chunkSizes[7]);
    if (reader.GetEndianness() != esfa::bit::Endianness::Native)
    {
        // Swap all u16 values (each entry is 2 u16s = 4 bytes total)
        for (size_t i = 0; i + 4 <= msm->chunk7Raw.size(); i += 4)
        {
            SwapU16At(msm->chunk7Raw, i + 0);
            SwapU16At(msm->chunk7Raw, i + 2);
        }
    }

    // Chunk 8: unknown structure, appears to be variable-length entries
    // Byte values suggest no multi-byte fields, or all bytes are already correct endian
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
        entry.bankOffset     = reader.ReadUInt32();
        entry.bankSize       = reader.ReadUInt32();
        entry.sampDataOffset = reader.ReadUInt32();
        entry.sampDataSize   = reader.ReadUInt32();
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

    // Each real group (bankSize != 0) has a valid group header at bankOffset.
    // bankSize == 0 entries are unused/padding slots and should be ignored.
    msm->groups.resize(groupCount);
    for (size_t i = 0; i < groupCount; ++i)
    {
        if (msm->groupDirectory[i].bankSize > 0)
        {
            msm->groups[i] = ReadGroup(
                reader, msm->chunkOffsets[5], msm->chunkOffsets[6], msm->groupDirectory[i], msm->sequenceDirectory);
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

    if (!msm->seEntries.empty())
    {
        constexpr size_t kSeEntrySize = 16;
        for (size_t i = 0; i < msm->seEntries.size(); ++i)
        {
            const MsmSeEntry& se = msm->seEntries[i];
            writer.Seek(
                static_cast<int64_t>(msm->chunkOffsets[4] + i * kSeEntrySize),
                esfa::stream::SeekOffsetType::Start);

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
            writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(se.padding.data())),
                          se.padding.size());
        }
    }
    else
    {
        WriteRawBlob(writer, msm->chunkOffsets[4], msm->chunk4Raw);
    }
    WriteRawBlob(writer, msm->chunkOffsets[7], msm->chunk7Raw);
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
