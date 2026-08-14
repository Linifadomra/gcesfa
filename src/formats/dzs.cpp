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

#include "gcesfa/formats/dzs.hpp"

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

namespace {

void WriteBytes(esfa::binary::Writer& writer, const void* data, size_t size)
{
    if (size == 0 || data == nullptr) {
        return;
    }
    writer.Write(const_cast<char*>(reinterpret_cast<const char*>(data)), static_cast<int32_t>(size));
}

static void WriteFourCC(esfa::binary::Writer& writer, uint32_t tag) {
    char bytes[4] = {
        static_cast<char>((tag >> 24) & 0xFF),
        static_cast<char>((tag >> 16) & 0xFF),
        static_cast<char>((tag >> 8) & 0xFF),
        static_cast<char>(tag & 0xFF)
    };
    writer.Write(bytes, 4);
}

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
    writer.SetEndianness(esfa::bit::Endianness::Native);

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
    auto dzs = std::make_shared<gcesfa::formats::DzsFile>();

    dzs->chunkCount = reader.ReadUInt32();
    if (dzs->chunkCount > 5000) {
        throw std::runtime_error("ParseDzs: invalid chunk count");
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
    uint32_t currentOffset = headerTableSize;

    // Align the first payload offset to a 4-byte boundary
    if (currentOffset % 4 != 0) {
        currentOffset += (4 - (currentOffset % 4));
    }

    std::vector<uint32_t> chunkOffsets(chunkCount, 0);
    for (uint32_t i = 0; i < chunkCount; ++i) {
        if (!dzs->chunks[i].data.empty()) {
            chunkOffsets[i] = currentOffset;
            currentOffset += static_cast<uint32_t>(dzs->chunks[i].data.size());
            if (currentOffset % 4 != 0) {
                currentOffset += (4 - (currentOffset % 4));
            }
        }
    }

    // Write chunk header table
    for (uint32_t i = 0; i < chunkCount; ++i) {
        WriteFourCC(writer, dzs->chunks[i].tag);
        writer.Write(dzs->chunks[i].entryCount);
        writer.Write(chunkOffsets[i]);
    }

    // Pad from header table to the first payload offset
    uint32_t writtenSoFar = headerTableSize;
    while (writtenSoFar < chunkOffsets[0] && chunkOffsets[0] != 0) {
        writer.Write(static_cast<uint8_t>(0));
        ++writtenSoFar;
    }

    // Write chunk payloads with 4-byte alignment padding
    for (uint32_t i = 0; i < chunkCount; ++i) {
        if (dzs->chunks[i].data.empty()) {
            continue;
        }

        WriteBytes(writer, dzs->chunks[i].data.data(), dzs->chunks[i].data.size());
        writtenSoFar += static_cast<uint32_t>(dzs->chunks[i].data.size());

        while (writtenSoFar % 4 != 0) {
            writer.Write(static_cast<uint8_t>(0));
            ++writtenSoFar;
        }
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
