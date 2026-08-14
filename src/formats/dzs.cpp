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
#include "esfa/processing/stream/stream.hpp"

namespace {

void WriteBytes(esfa::binary::Writer& writer, const void* data, size_t size)
{
    if (size == 0 || data == nullptr) {
        return;
    }
    const uint8_t* ptr = reinterpret_cast<const uint8_t*>(data);
    for (size_t i = 0; i < size; ++i) {
        writer.Write(ptr[i]);
    }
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
        writer.Write(dzs->chunks[i].tag);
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
