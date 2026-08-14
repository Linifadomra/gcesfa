#pragma once

/**
 * @file dzs.hpp
 *
 * Data model and reader/writer for Nintendo DZS and DZR stage/room scene layout files.
 *
 * References:
 *  - https://wiki.cloudmodding.com/tww/DZR_and_DZS
 *  - https://wiki.cloudmodding.com/zgcn/List_of_Chunk_Types
 *  - JSystem / Twilight Princess stage engine (d_stage.h, d_stage.cpp)
 */

#include <cstdint>
#include <memory>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

struct DzsChunkHeader {
    uint32_t tag = 0;                       // FourCC chunk identifier (such as 'STAG', 'ACTR', 'PLYR')
    uint32_t entryCount = 0;                // Number of entry items in the chunk
    uint32_t offset = 0;                    // Byte offset from start of file to chunk data
};

struct DzsChunk {
    uint32_t tag = 0;                       // FourCC chunk identifier
    uint32_t entryCount = 0;                // Number of entry items
    uint32_t offset = 0;                    // Original file offset
    std::vector<uint8_t> data;              // Raw chunk entry payload
};

class DzsFile : public esfa::interface::ParsedAsset {
public:
    uint32_t chunkCount = 0;
    std::vector<DzsChunk> chunks;
};

void RegisterDzs(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
