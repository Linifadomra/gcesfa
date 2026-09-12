/**
 * @file dzs.cpp
 *
 * Parser and exporter for Nintendo DZS and DZR stage/room scene layout files.
 *
 * References:
 *  - https://wiki.cloudmodding.com/tww/DZR_and_DZS
 *  - https://wiki.cloudmodding.com/zgcn/List_of_Chunk_Types
 *  - JSystem / Twilight Princess stage engine (d_stage.h, d_stage.cpp)
 */

#include "gcesfa/formats/scene/dzs.hpp"

#include <set>
#include <string>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "esfa/processing/stream/stream.hpp"
#include "gcesfa/utils/writer_utils.hpp"

namespace {

using gcesfa::utils::WriteFourCC;
using gcesfa::utils::WriteBytes;


gcesfa::formats::DzsChunkKind ChunkKindForTag(uint32_t tag)
{
    switch (tag) {
    case 0x53544147: return gcesfa::formats::DzsChunkKind::Stag;   // 'STAG'
    case 0x53434C53: return gcesfa::formats::DzsChunkKind::Scls;   // 'SCLS'
    case 0x5241524F: return gcesfa::formats::DzsChunkKind::Arrow;  // 'RARO'
    case 0x41524F42: return gcesfa::formats::DzsChunkKind::Arrow;  // 'AROB'
    case 0x534F554E: return gcesfa::formats::DzsChunkKind::Sound;  // 'SOUN'
    default: return gcesfa::formats::DzsChunkKind::Generic;
    }
}

uint32_t EntrySize(gcesfa::formats::DzsChunkKind kind)
{
    switch (kind) {
    case gcesfa::formats::DzsChunkKind::Stag: return 0x3C;
    case gcesfa::formats::DzsChunkKind::Scls: return 0x0D;
    case gcesfa::formats::DzsChunkKind::Arrow: return 0x14;
    case gcesfa::formats::DzsChunkKind::Sound: return 0x1C;
    default: return 0;
    }
}

struct DzsFieldSwap {
    uint32_t offset;
    uint8_t width;
};

struct DzsChunkLayout {
    uint32_t stride;
    const DzsFieldSwap* fields;
    size_t fieldCount;
};

void SwapInPlace(uint8_t* p, uint8_t width)
{
    for (uint8_t i = 0; i < width / 2; ++i) {
        std::swap(p[i], p[width - 1 - i]);
    }
}

uint32_t ReadBE32(const uint8_t* p)
{
    return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

void SwapFixedStride(std::vector<uint8_t>& data, uint32_t entryCount, const DzsChunkLayout& layout)
{
    if (layout.stride == 0) {
        return;
    }
    for (uint32_t e = 0; e < entryCount; ++e) {
        const size_t base = static_cast<size_t>(e) * layout.stride;
        if (base + layout.stride > data.size()) {
            break;
        }
        for (size_t f = 0; f < layout.fieldCount; ++f) {
            const DzsFieldSwap& fld = layout.fields[f];
            if (base + fld.offset + fld.width > data.size()) {
                continue;
            }
            SwapInPlace(data.data() + base + fld.offset, fld.width);
        }
    }
}

const DzsFieldSwap kFieldsDPnt[] = { {0x04, 4}, {0x08, 4}, {0x0C, 4} };
const DzsFieldSwap kFieldsDPath[] = { {0x00, 2}, {0x02, 2}, {0x08, 4} };
const DzsFieldSwap kFieldsMult[] = { {0x00, 4}, {0x04, 4}, {0x08, 2} };
const DzsFieldSwap kFieldsMem0[] = { {0x00, 4} };
const DzsFieldSwap kFieldsActor[] = {
    {0x08, 4}, {0x0C, 4}, {0x10, 4}, {0x14, 4}, {0x18, 2}, {0x1A, 2}, {0x1C, 2}, {0x1E, 2}
};
const DzsFieldSwap kFieldsCamera[] = { {0x14, 2}, {0x16, 2} };
const DzsFieldSwap kFieldsPlight[] = { {0x00, 4}, {0x04, 4}, {0x08, 4}, {0x0C, 4} };
const DzsFieldSwap kFieldsLightVec[] = {
    {0x00, 4}, {0x04, 4}, {0x08, 4}, {0x0C, 4}, {0x10, 4}, {0x14, 4}, {0x18, 4}
};
const DzsFieldSwap kFieldsPselect[] = { {0x08, 4} };
const DzsFieldSwap kFieldsPalette[] = { {0x24, 4}, {0x28, 4} };
const DzsFieldSwap kFieldsFloor[] = { {0x00, 4} };
const DzsFieldSwap kFieldsDMap[] = { {0x00, 4}, {0x04, 4}, {0x08, 4}, {0x0C, 4} };
const DzsFieldSwap kFieldsSound[] = { {0x08, 4}, {0x0C, 4}, {0x10, 4} };
const DzsFieldSwap kFieldsTresure[] = { {0x04, 4}, {0x08, 4}, {0x0C, 4} };
const DzsFieldSwap kFieldsFiliA[] = { {0x00, 4}, {0x04, 4}, {0x08, 4}, {0x0C, 4}, {0x1C, 2} };
const DzsFieldSwap kFieldsFiliB[] = {
    {0x00, 4}, {0x04, 4}, {0x08, 4}, {0x0C, 4}, {0x14, 4}, {0x18, 4}, {0x1C, 2}
};

bool IsLayerTag(uint32_t tag, char a, char b, char c)
{
    const char c0 = static_cast<char>((tag >> 24) & 0xFF);
    const char c1 = static_cast<char>((tag >> 16) & 0xFF);
    const char c2 = static_cast<char>((tag >> 8) & 0xFF);
    const char c3 = static_cast<char>(tag & 0xFF);
    if (c0 != a || c1 != b || c2 != c) {
        return false;
    }
    return (c3 >= 0x30 && c3 <= 0x39) || (c3 >= 0x61 && c3 <= 0x65);
}

void SwapRevt(std::vector<uint8_t>& data, uint32_t entryCount)
{
    for (uint32_t e = 0; e < entryCount; ++e) {
        const size_t base = static_cast<size_t>(e) * 0x1C;
        if (base + 0x1C > data.size()) {
            break;
        }
        if (data[base] == 0) {
            SwapInPlace(data.data() + base + 0x14, 2);
        }
    }
}

void SwapRtbl(gcesfa::formats::DzsChunk& chunk)
{
    std::vector<uint8_t>& data = chunk.data;
    const uint32_t chunkStart = chunk.offset;
    const uint32_t chunkEnd = chunkStart + static_cast<uint32_t>(data.size());
    std::set<uint32_t> swappedRecords;

    for (uint32_t i = 0; i < chunk.entryCount; ++i) {
        const size_t slot = static_cast<size_t>(i) * 4;
        if (slot + 4 > data.size()) {
            break;
        }
        const uint32_t recordOffset = ReadBE32(data.data() + slot);
        SwapInPlace(data.data() + slot, 4);

        if (recordOffset < chunkStart || recordOffset + 8 > chunkEnd) {
            continue;
        }
        if (!swappedRecords.insert(recordOffset).second) {
            continue;
        }
        SwapInPlace(data.data() + (recordOffset - chunkStart) + 4, 4);
    }
}

void SwapMpatIndices(std::vector<uint8_t>& d, uint32_t dataOff, uint8_t dataNum,
                     uint32_t& maxIndex, bool& sawIndex)
{
    const size_t n = d.size();
    for (uint32_t k = 0; k < dataNum; ++k) {
        const size_t io = static_cast<size_t>(dataOff) + static_cast<size_t>(k) * 2;
        if (io + 2 > n) {
            break;
        }
        const uint32_t idx = (static_cast<uint32_t>(d[io]) << 8) | d[io + 1];
        if (!sawIndex || idx > maxIndex) {
            maxIndex = idx;
            sawIndex = true;
        }
        SwapInPlace(d.data() + io, 2);
    }
}

void SwapMpat(gcesfa::formats::DzsChunk& chunk)
{
    std::vector<uint8_t>& d = chunk.data;
    const size_t n = d.size();
    if (n < 0x0C) {
        return;
    }

    const uint8_t floorNum = d[0x00];
    const uint32_t floorOff = ReadBE32(d.data() + 0x04);
    const uint32_t vtxOff = ReadBE32(d.data() + 0x08);
    SwapInPlace(d.data() + 0x04, 4);
    SwapInPlace(d.data() + 0x08, 4);

    uint32_t maxIndex = 0;
    bool sawIndex = false;
    std::set<uint32_t> seenData;

    for (uint32_t f = 0; f < floorNum; ++f) {
        const size_t fo = static_cast<size_t>(floorOff) + static_cast<size_t>(f) * 8;
        if (fo + 8 > n) {
            break;
        }
        const uint8_t groupNum = d[fo + 0x01];
        const uint32_t groupOff = ReadBE32(d.data() + fo + 0x04);
        SwapInPlace(d.data() + fo + 0x04, 4);

        for (uint32_t g = 0; g < groupNum; ++g) {
            const size_t go = static_cast<size_t>(groupOff) + static_cast<size_t>(g) * 0x14;
            if (go + 0x14 > n) {
                break;
            }
            const uint8_t lineNum = d[go + 0x02];
            const uint8_t polyNum = d[go + 0x04];
            const uint32_t lineOff = ReadBE32(d.data() + go + 0x08);
            const uint32_t polyOff = ReadBE32(d.data() + go + 0x10);
            SwapInPlace(d.data() + go + 0x08, 4);
            SwapInPlace(d.data() + go + 0x10, 4);

            for (uint32_t l = 0; l < lineNum; ++l) {
                const size_t lo = static_cast<size_t>(lineOff) + static_cast<size_t>(l) * 8;
                if (lo + 8 > n) {
                    break;
                }
                const uint8_t dataNum = d[lo + 0x02];
                const uint32_t dataOff = ReadBE32(d.data() + lo + 0x04);
                SwapInPlace(d.data() + lo + 0x04, 4);
                if (seenData.insert(dataOff).second) {
                    SwapMpatIndices(d, dataOff, dataNum, maxIndex, sawIndex);
                }
            }

            for (uint32_t pi = 0; pi < polyNum; ++pi) {
                const size_t po = static_cast<size_t>(polyOff) + static_cast<size_t>(pi) * 8;
                if (po + 8 > n) {
                    break;
                }
                const uint8_t dataNum = d[po + 0x01];
                const uint32_t dataOff = ReadBE32(d.data() + po + 0x04);
                SwapInPlace(d.data() + po + 0x04, 4);
                if (seenData.insert(dataOff).second) {
                    SwapMpatIndices(d, dataOff, dataNum, maxIndex, sawIndex);
                }
            }
        }
    }

    if (sawIndex) {
        const size_t count = (static_cast<size_t>(maxIndex) + 1) * 2;
        for (size_t v = 0; v < count; ++v) {
            const size_t vo = static_cast<size_t>(vtxOff) + v * 4;
            if (vo + 4 > n) {
                break;
            }
            SwapInPlace(d.data() + vo, 4);
        }
    }
}

void SwapUnit(gcesfa::formats::DzsChunk& chunk)
{
    std::vector<uint8_t>& d = chunk.data;
    const size_t n = d.size();
    if (n < 0x10) {
        return;
    }

    const uint32_t groupNum = ReadBE32(d.data() + 0x00);
    const uint32_t groupOff = ReadBE32(d.data() + 0x04);
    const uint32_t unkCOff = ReadBE32(d.data() + 0x0C);
    SwapInPlace(d.data() + 0x00, 4);
    SwapInPlace(d.data() + 0x04, 4);
    SwapInPlace(d.data() + 0x08, 4);
    SwapInPlace(d.data() + 0x0C, 4);

    for (uint32_t g = 0; g < groupNum; ++g) {
        const size_t go = static_cast<size_t>(groupOff) + static_cast<size_t>(g) * 4;
        if (go + 4 > n) {
            break;
        }
        SwapInPlace(d.data() + go + 0x02, 2);
    }

    for (uint32_t e = 0; e < chunk.entryCount; ++e) {
        const size_t eo = static_cast<size_t>(unkCOff) + static_cast<size_t>(e) * 0x18;
        if (eo + 0x18 > n) {
            break;
        }
        SwapInPlace(d.data() + eo + 0x06, 2);
        SwapInPlace(d.data() + eo + 0x08, 4);
        SwapInPlace(d.data() + eo + 0x0C, 4);
        SwapInPlace(d.data() + eo + 0x10, 4);
    }
}

bool IsRoomNumberedDzsName(const std::string& i_name)
{
    size_t slash = i_name.find_last_of("/\\");
    std::string base = (slash == std::string::npos) ? i_name : i_name.substr(slash + 1);
    if (base.size() < 9) {
        return false;
    }
    if (base.compare(0, 4, "room") != 0) {
        return false;
    }
    if (base.compare(base.size() - 4, 4, ".dzs") != 0) {
        return false;
    }
    for (size_t i = 4; i + 4 < base.size(); ++i) {
        if (base[i] < 0x30 || base[i] > 0x39) {
            return false;
        }
    }
    return true;
}

bool SwapDzsPayloadInPlace(gcesfa::formats::DzsChunk& chunk, bool i_isRoomNumberedDzs)
{
    const uint32_t tag = chunk.tag;

    if (tag == 0x5254424C) { SwapRtbl(chunk); return true; }
    if (tag == 0x4D504154 || IsLayerTag(tag, 0x4D, 0x50, 0x41)) { SwapMpat(chunk); return true; }
    if (IsLayerTag(tag, 0x55, 0x4E, 0x49)) { SwapUnit(chunk); return true; }
    if (tag == 0x52455654) { SwapRevt(chunk.data, chunk.entryCount); return true; }

    if (tag == 0x46494C49) {
        const DzsChunkLayout layout = i_isRoomNumberedDzs
            ? DzsChunkLayout{0x20, kFieldsFiliB, 7}
            : DzsChunkLayout{0x20, kFieldsFiliA, 5};
        SwapFixedStride(chunk.data, chunk.entryCount, layout);
        return true;
    }

    if (tag == 0x50504E54 || tag == 0x5250504E) {
        SwapFixedStride(chunk.data, chunk.entryCount, {0x10, kFieldsDPnt, 3});
        return true;
    }
    if (tag == 0x50415448 || tag == 0x52504154) {
        SwapFixedStride(chunk.data, chunk.entryCount, {0x0C, kFieldsDPath, 3});
        return true;
    }
    if (tag == 0x4D554C54) {
        SwapFixedStride(chunk.data, chunk.entryCount, {0x0C, kFieldsMult, 3});
        return true;
    }
    if (tag == 0x4D454D30) {
        SwapFixedStride(chunk.data, chunk.entryCount, {0x04, kFieldsMem0, 1});
        return true;
    }
    if (tag == 0x4D454330) {
        return true;
    }

    if (tag == 0x54524553 || IsLayerTag(tag, 0x54, 0x52, 0x45)) {
        if (i_isRoomNumberedDzs) {
            SwapFixedStride(chunk.data, chunk.entryCount, {0x14, kFieldsTresure, 3});
        } else {
            SwapFixedStride(chunk.data, chunk.entryCount, {0x20, kFieldsActor, 8});
        }
        return true;
    }

    if (tag == 0x41435452 || tag == 0x54474F42 || tag == 0x504C5952 ||
        IsLayerTag(tag, 0x41, 0x43, 0x54)) {
        SwapFixedStride(chunk.data, chunk.entryCount, {0x20, kFieldsActor, 8});
        return true;
    }

    if (tag == 0x54475343 || tag == 0x53434F42 || tag == 0x54474452 || tag == 0x446F6F72 ||
        IsLayerTag(tag, 0x53, 0x43, 0x4F) || IsLayerTag(tag, 0x44, 0x6F, 0x6F)) {
        SwapFixedStride(chunk.data, chunk.entryCount, {0x24, kFieldsActor, 8});
        return true;
    }

    if (tag == 0x43414D52 || tag == 0x5243414D) {
        SwapFixedStride(chunk.data, chunk.entryCount, {0x18, kFieldsCamera, 2});
        return true;
    }
    if (tag == 0x4C474854) {
        SwapFixedStride(chunk.data, chunk.entryCount, {0x1C, kFieldsPlight, 4});
        return true;
    }
    if (IsLayerTag(tag, 0x4C, 0x47, 0x54)) {
        SwapFixedStride(chunk.data, chunk.entryCount, {0x20, kFieldsLightVec, 7});
        return true;
    }
    if (IsLayerTag(tag, 0x43, 0x6F, 0x6C)) {
        SwapFixedStride(chunk.data, chunk.entryCount, {0x0C, kFieldsPselect, 1});
        return true;
    }
    if (IsLayerTag(tag, 0x50, 0x41, 0x4C)) {
        SwapFixedStride(chunk.data, chunk.entryCount, {0x34, kFieldsPalette, 2});
        return true;
    }
    if (tag == 0x464C4F52) {
        SwapFixedStride(chunk.data, chunk.entryCount, {0x14, kFieldsFloor, 1});
        return true;
    }
    if (tag == 0x444D4150) {
        SwapFixedStride(chunk.data, chunk.entryCount, {0x10, kFieldsDMap, 4});
        return true;
    }
    if (tag == 0x534F4E44 || IsLayerTag(tag, 0x53, 0x4F, 0x4E)) {
        SwapFixedStride(chunk.data, chunk.entryCount, {0x1C, kFieldsSound, 3});
        return true;
    }

    if (IsLayerTag(tag, 0x45, 0x6E, 0x76) || IsLayerTag(tag, 0x56, 0x52, 0x42) ||
        tag == 0x56697274 || tag == 0x45564C59 || tag == 0x4C424E4B) {
        return true;
    }

    return false;
}

void ParseTypedChunk(gcesfa::formats::DzsChunk& chunk)
{
    uint32_t entrySize = EntrySize(chunk.kind);
    if (entrySize == 0 || chunk.data.size() < entrySize || chunk.entryCount == 0) {
        return;
    }

    auto stream = std::make_shared<esfa::stream::MemoryStream>(chunk.data);
    esfa::binary::Reader reader(stream);
    reader.SetEndianness(esfa::bit::Endianness::Big);

    uint32_t maxCount = static_cast<uint32_t>(chunk.data.size()) / entrySize;
    uint32_t count = std::min(chunk.entryCount, maxCount);

    switch (chunk.kind) {
    case gcesfa::formats::DzsChunkKind::Stag: {
        chunk.stagEntries.resize(count);
        for (auto& e : chunk.stagEntries) {
            e.near_ = reader.ReadSingle();
            e.far_ = reader.ReadSingle();
            e.cameraType = reader.ReadUByte();
            e.stageFlags = reader.ReadUByte();
            e.stageOptions = reader.ReadUInt16();
            e.stageParams = reader.ReadUInt32();
            e.stageParams2 = reader.ReadUInt32();
            for (int i = 0; i < 6; ++i) e.reserved[i] = reader.ReadUByte();
            e.gapLevel = static_cast<int16_t>(reader.ReadUInt16());
            e.rangeUp = static_cast<int16_t>(reader.ReadUInt16());
            e.rangeDown = static_cast<int16_t>(reader.ReadUInt16());
            e.field_0x20 = reader.ReadSingle();
            e.field_0x24 = reader.ReadSingle();
            e.msgGroup = reader.ReadUByte();
            e.pad29 = reader.ReadUByte();
            e.stageTitleNo = reader.ReadUInt16();
            for (int i = 0; i < 16; ++i) e.particleNo[i] = reader.ReadUByte();
        }
        break;
    }

    case gcesfa::formats::DzsChunkKind::Scls: {
        chunk.sclsEntries.resize(count);
        for (auto& e : chunk.sclsEntries) {
            for (int i = 0; i < 8; ++i) e.stage[i] = static_cast<char>(reader.ReadUByte());
            e.start = reader.ReadUByte();
            e.room = static_cast<int8_t>(reader.ReadUByte());
            e.timeHigh = reader.ReadUByte();
            e.sceneOptions = reader.ReadUByte();
            e.wipe = reader.ReadUByte();
        }
        break;
    }

    case gcesfa::formats::DzsChunkKind::Arrow: {
        chunk.arrowEntries.resize(count);
        for (auto& e : chunk.arrowEntries) {
            e.posX = reader.ReadSingle();
            e.posY = reader.ReadSingle();
            e.posZ = reader.ReadSingle();
            e.angleX = static_cast<int16_t>(reader.ReadUInt16());
            e.angleY = static_cast<int16_t>(reader.ReadUInt16());
            e.angleZ = static_cast<int16_t>(reader.ReadUInt16());
            e.padding = static_cast<int16_t>(reader.ReadUInt16());
        }
        break;
    }

    case gcesfa::formats::DzsChunkKind::Sound: {
        chunk.soundEntries.resize(count);
        for (auto& e : chunk.soundEntries) {
            for (int i = 0; i < 8; ++i) e.name[i] = static_cast<char>(reader.ReadUByte());
            e.posX = reader.ReadSingle();
            e.posY = reader.ReadSingle();
            e.posZ = reader.ReadSingle();
            for (int i = 0; i < 7; ++i) e.params[i] = reader.ReadUByte();
        }
        break;
    }

    default:
        break;
    }
}

void SerializeStagEntry(esfa::binary::Writer& writer, const gcesfa::formats::DzsStagEntry& e)
{
    writer.Write(e.near_);
    writer.Write(e.far_);
    writer.Write(e.cameraType);
    writer.Write(e.stageFlags);
    writer.Write(e.stageOptions);
    writer.Write(e.stageParams);
    writer.Write(e.stageParams2);
    WriteBytes(writer, e.reserved, 6);
    writer.Write(static_cast<uint16_t>(e.gapLevel));
    writer.Write(static_cast<uint16_t>(e.rangeUp));
    writer.Write(static_cast<uint16_t>(e.rangeDown));
    writer.Write(e.field_0x20);
    writer.Write(e.field_0x24);
    writer.Write(e.msgGroup);
    writer.Write(e.pad29);
    writer.Write(e.stageTitleNo);
    WriteBytes(writer, e.particleNo, 16);
}

void SerializeSclsEntry(esfa::binary::Writer& writer, const gcesfa::formats::DzsSclsEntry& e)
{
    WriteBytes(writer, e.stage, 8);
    writer.Write(e.start);
    writer.Write(static_cast<uint8_t>(e.room));
    writer.Write(e.timeHigh);
    writer.Write(e.sceneOptions);
    writer.Write(e.wipe);
}

void SerializeArrowEntry(esfa::binary::Writer& writer, const gcesfa::formats::DzsArrowEntry& e)
{
    writer.Write(e.posX);
    writer.Write(e.posY);
    writer.Write(e.posZ);
    writer.Write(static_cast<uint16_t>(e.angleX));
    writer.Write(static_cast<uint16_t>(e.angleY));
    writer.Write(static_cast<uint16_t>(e.angleZ));
    writer.Write(static_cast<uint16_t>(e.padding));
}

void SerializeSoundEntry(esfa::binary::Writer& writer, const gcesfa::formats::DzsSoundEntry& e)
{
    WriteBytes(writer, e.name, 8);
    writer.Write(e.posX);
    writer.Write(e.posY);
    writer.Write(e.posZ);
    WriteBytes(writer, e.params, 7);
}

void RebuildTypedChunkData(gcesfa::formats::DzsChunk& chunk)
{
    auto stream = std::make_shared<esfa::stream::MemoryStream>();
    esfa::binary::Writer writer(stream);
    switch (chunk.kind) {
    case gcesfa::formats::DzsChunkKind::Stag:
        for (const auto& e : chunk.stagEntries) SerializeStagEntry(writer, e);
        break;
    case gcesfa::formats::DzsChunkKind::Scls:
        for (const auto& e : chunk.sclsEntries) SerializeSclsEntry(writer, e);
        break;
    case gcesfa::formats::DzsChunkKind::Arrow:
        for (const auto& e : chunk.arrowEntries) SerializeArrowEntry(writer, e);
        break;
    case gcesfa::formats::DzsChunkKind::Sound:
        for (const auto& e : chunk.soundEntries) SerializeSoundEntry(writer, e);
        break;
    default:
        return;
    }
    writer.Close();

    std::vector<uint8_t> serialized = stream->GetBuffer();
    if (serialized.size() < chunk.data.size()) {
        serialized.resize(chunk.data.size(), 0);
    }
    chunk.data = std::move(serialized);
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseDzs(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 4) {
        throw std::runtime_error("ParseDzs: file size too small for header");
    }

    const bool isRoomNumberedDzs = IsRoomNumberedDzsName(meta.sourceFile.filename().string());

    auto dzs = std::make_shared<gcesfa::formats::DzsFile>();

    dzs->chunkCount = reader.ReadUInt32();
    if (dzs->chunkCount > 5000 || (4 + static_cast<size_t>(dzs->chunkCount) * 12) > meta.size) {
        throw std::runtime_error("ParseDzs: invalid chunk count " + std::to_string(dzs->chunkCount));
    }

    struct RawHeader {
        uint32_t tag;
        uint32_t entryCount;
        uint32_t offset;
    };

    std::vector<RawHeader> rawHeaders(dzs->chunkCount);
    for (uint32_t i = 0; i < dzs->chunkCount; ++i) {
        rawHeaders[i].tag = reader.ReadUInt32();
        rawHeaders[i].entryCount = reader.ReadUInt32();
        rawHeaders[i].offset = reader.ReadUInt32();
    }

    // Collect all valid chunk offsets to determine chunk boundaries
    std::vector<uint32_t> sortedOffsets;
    for (const auto& h : rawHeaders) {
        if (h.offset > 0 && h.offset < meta.size) {
            sortedOffsets.push_back(h.offset);
        }
    }
    std::sort(sortedOffsets.begin(), sortedOffsets.end());
    sortedOffsets.erase(std::unique(sortedOffsets.begin(), sortedOffsets.end()), sortedOffsets.end());

    dzs->chunks.resize(dzs->chunkCount);
    for (uint32_t i = 0; i < dzs->chunkCount; ++i) {
        auto& chunk = dzs->chunks[i];
        chunk.tag = rawHeaders[i].tag;
        chunk.entryCount = rawHeaders[i].entryCount;
        chunk.offset = rawHeaders[i].offset;
        chunk.kind = ChunkKindForTag(chunk.tag);

        if (chunk.offset >= meta.size || chunk.offset == 0) {
            continue;
        }

        // Find end of current chunk data
        uint32_t nextOffset = meta.size;
        auto it = std::upper_bound(sortedOffsets.begin(), sortedOffsets.end(), chunk.offset);
        if (it != sortedOffsets.end()) {
            nextOffset = *it;
        }

        uint32_t chunkDataSize = (nextOffset > chunk.offset) ? (nextOffset - chunk.offset) : 0;
        if (chunkDataSize > 0) {
            chunk.data.resize(chunkDataSize);
            reader.Seek(chunk.offset, esfa::stream::SeekOffsetType::Start);
            reader.Read(reinterpret_cast<char*>(chunk.data.data()), static_cast<int32_t>(chunkDataSize));

            ParseTypedChunk(chunk);
            SwapDzsPayloadInPlace(chunk, isRoomNumberedDzs);
        }
    }

    return dzs;
}

void ExportDzs(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto dzs = std::static_pointer_cast<gcesfa::formats::DzsFile>(asset);

    for (auto& chunk : dzs->chunks) {
        RebuildTypedChunkData(chunk);
    }

    uint32_t chunkCount = static_cast<uint32_t>(dzs->chunks.size());
    writer.Write(chunkCount);

    uint32_t headerTableSize = 4 + chunkCount * 12;
    std::vector<uint32_t> chunkOffsets(chunkCount, 0);
    for (uint32_t i = 0; i < chunkCount; ++i) {
        if (!dzs->chunks[i].data.empty()) {
            chunkOffsets[i] = dzs->chunks[i].offset;
        }
    }

    // Write chunk header table
    for (uint32_t i = 0; i < chunkCount; ++i) {
        WriteFourCC(writer, dzs->chunks[i].tag);
        writer.Write(dzs->chunks[i].entryCount);
        writer.Write(chunkOffsets[i]);
    }

    std::vector<uint32_t> order;
    order.reserve(chunkCount);
    for (uint32_t i = 0; i < chunkCount; ++i) {
        if (!dzs->chunks[i].data.empty()) {
            order.push_back(i);
        }
    }
    std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) {
        return chunkOffsets[a] < chunkOffsets[b];
    });

    uint32_t writtenSoFar = headerTableSize;
    for (uint32_t idx : order) {
        while (writtenSoFar < chunkOffsets[idx]) {
            writer.Write(static_cast<uint8_t>(0));
            ++writtenSoFar;
        }
        WriteBytes(writer, dzs->chunks[idx].data.data(), dzs->chunks[idx].data.size());
        writtenSoFar += static_cast<uint32_t>(dzs->chunks[idx].data.size());
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterDzs(esfa::interface::Registry& registry)
{
    registry.RegisterReader("dzs", ParseDzs);
    registry.RegisterWriter("dzs", ExportDzs);
    registry.RegisterReader("dzr", ParseDzs);
    registry.RegisterWriter("dzr", ExportDzs);
}

} // namespace gcesfa::formats
