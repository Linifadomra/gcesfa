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

enum class DzsChunkKind {
    Stag,       // 'STAG'
    Scls,       // 'SCLS'
    Arrow,      // 'RARO' / 'AROB'
    Sound,      // 'SOUN'
    Generic,
};

struct DzsStagEntry {
    float near_ = 0.0f;             // 0x00 mNear
    float far_ = 0.0f;              // 0x04 mFar
    uint8_t cameraType = 0;         // 0x08
    uint8_t stageFlags = 0;         // 0x09 bit0 keyDisplay, bits1-5 saveTableNo, bits6-7 wolfDashType
    uint16_t stageOptions = 0;      // 0x0A bits0-2 upButton, bits3-10 particleNo, bit12 archiveHeap, bits13-15 miniMap
    uint32_t stageParams = 0;       // 0x0C bits8-15 timeH, bits16-18 stageType, bits20-27 arg0
    uint32_t stageParams2 = 0;      // 0x10 bits0-15 cullPoint, bits24-31 escapeWarp
    uint8_t reserved[6] = {0};      // 0x14 unknown
    int16_t gapLevel = 0;           // 0x1A
    int16_t rangeUp = 0;            // 0x1C
    int16_t rangeDown = 0;          // 0x1E
    float field_0x20 = 0.0f;        // 0x20 unresolved
    float field_0x24 = 0.0f;        // 0x24 unresolved
    uint8_t msgGroup = 0;           // 0x28
    uint8_t pad29 = 0;              // 0x29
    uint16_t stageTitleNo = 0;      // 0x2A
    uint8_t particleNo[16] = {0};   // 0x2C
};                                  // Size: 0x3C

struct DzsSclsEntry {
    char stage[8] = {0};            // 0x00 stage name
    uint8_t start = 0;              // 0x08
    int8_t room = 0;                // 0x09
    uint8_t timeHigh = 0;           // 0x0A bits4-7 feed timeH
    uint8_t sceneOptions = 0;       // 0x0B bits0-3 sceneLayer, bit4 timeH bit, bits5-7 wipeTime
    uint8_t wipe = 0;               // 0x0C
};                                  // Size: 0x0D

struct DzsArrowEntry {
    float posX = 0.0f;              // 0x00
    float posY = 0.0f;              // 0x04
    float posZ = 0.0f;              // 0x08
    int16_t angleX = 0;             // 0x0C
    int16_t angleY = 0;             // 0x0E
    int16_t angleZ = 0;             // 0x10
    int16_t padding = 0;            // 0x12 no consumer found
};                                  // Size: 0x14

struct DzsSoundEntry {
    char name[8] = {0};             // 0x00 sound name
    float posX = 0.0f;              // 0x08
    float posY = 0.0f;              // 0x0C
    float posZ = 0.0f;              // 0x10
    uint8_t params[7] = {0};        // 0x14 unresolved sound parameters
};                                  // Size: 0x1C

struct DzsChunk {
    uint32_t tag = 0;                       // FourCC chunk identifier
    uint32_t entryCount = 0;                // Number of entry items
    uint32_t offset = 0;                    // Original file offset
    DzsChunkKind kind = DzsChunkKind::Generic;
    std::vector<uint8_t> data;              // Raw chunk entry payload

    std::vector<DzsStagEntry> stagEntries;
    std::vector<DzsSclsEntry> sclsEntries;
    std::vector<DzsArrowEntry> arrowEntries;
    std::vector<DzsSoundEntry> soundEntries;
};

class DzsFile : public esfa::interface::ParsedAsset {
public:
    uint32_t chunkCount = 0;
    std::vector<DzsChunk> chunks;
};

void RegisterDzs(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
