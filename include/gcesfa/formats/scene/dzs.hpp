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

#include <array>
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

// Stage Environment and Settings Chunk Entry (0x3C bytes).
struct DzsStagEntry {
    float near_ = 0.0f;                     ///< Camera near clipping plane distance (mNear)
    float far_ = 0.0f;                      ///< Camera far clipping plane distance (mFar)
    uint8_t cameraType = 0;                 ///< Stage default camera behavior type
    uint8_t stageFlags = 0;                 ///< Stage flags (bit0 keyDisplay, bits1-5 saveTableNo, bits6-7 wolfDashType)
    uint16_t stageOptions = 0;              ///< Stage options (bits0-2 upButton, bits3-10 particleNo, bit12 archiveHeap, bits13-15 miniMap)
    uint32_t stageParams = 0;               ///< Stage parameters (bits8-15 timeH, bits16-18 stageType, bits20-27 arg0)
    uint32_t stageParams2 = 0;              ///< Additional stage parameters (bits0-15 cullPoint, bits24-31 escapeWarp)
    uint8_t reserved[6] = {0};              ///< Reserved parameter field
    int16_t gapLevel = 0;                   ///< Stage gap level parameter
    int16_t rangeUp = 0;                    ///< Upper vertical range
    int16_t rangeDown = 0;                  ///< Lower vertical range
    float field_0x20 = 0.0f;                ///< Reserved floating point attribute
    float field_0x24 = 0.0f;                ///< Reserved floating point attribute
    uint8_t msgGroup = 0;                   ///< Message group index
    uint8_t pad29 = 0;                      ///< Alignment padding
    uint16_t stageTitleNo = 0;              ///< Stage title message ID
    uint8_t particleNo[16] = {0};           ///< Stage particle bank index table
};

// Stage Scene Change / Exit Chunk Entry (0x0D bytes).
struct DzsSclsEntry {
    char stage[8] = {0};                    ///< Destination stage name ASCII string (8 bytes)
    uint8_t start = 0;                      ///< Destination spawn / start point ID
    int8_t room = 0;                        ///< Destination room ID (-1 for current room)
    uint8_t timeHigh = 0;                   ///< Time transition parameters (bits4-7 timeH)
    uint8_t sceneOptions = 0;               ///< Scene options (bits0-3 sceneLayer, bit4 timeH bit, bits5-7 wipeTime)
    uint8_t wipe = 0;                       ///< Screen transition wipe effect type
};

// Stage Actor / Arrow Positioning Chunk Entry (0x14 bytes).
struct DzsArrowEntry {
    float posX = 0.0f;                      ///< X world position coordinate
    float posY = 0.0f;                      ///< Y world position coordinate
    float posZ = 0.0f;                      ///< Z world position coordinate
    int16_t angleX = 0;                     ///< X rotation angle
    int16_t angleY = 0;                     ///< Y rotation angle
    int16_t angleZ = 0;                     ///< Z rotation angle
    int16_t padding = 0;                    ///< Alignment padding
};

// Stage Ambient Sound Source Chunk Entry (0x1C bytes).
struct DzsSoundEntry {
    char name[8] = {0};                     ///< Ambient sound effect identifier string
    float posX = 0.0f;                      ///< Sound emitter X coordinate
    float posY = 0.0f;                      ///< Sound emitter Y coordinate
    float posZ = 0.0f;                      ///< Sound emitter Z coordinate
    uint8_t params[7] = {0};                ///< Sound source parameters (volume, radius, modulation)
    uint8_t padding = 0;                    ///< Alignment padding to 0x1C bytes
};

// Scene Layer Chunk Section Header (0x0C bytes).
struct DzsChunk {
    uint32_t tag = 0;                          ///< FourCC chunk identifier ('STAG', 'SCLS', 'AROB', 'SOUN')
    uint32_t entryCount = 0;                   ///< Number of entries in chunk
    uint32_t offset = 0;                       ///< Original file offset to chunk entries
    DzsChunkKind kind = DzsChunkKind::Generic; ///< Decoded chunk kind discriminator
    std::vector<uint8_t> data;                 ///< Raw chunk entry payload

    std::vector<DzsStagEntry> stagEntries;   ///< Parsed STAG entries (when kind == Stag)
    std::vector<DzsSclsEntry> sclsEntries;   ///< Parsed SCLS entries (when kind == Scls)
    std::vector<DzsArrowEntry> arrowEntries; ///< Parsed RARO/AROB entries (kind == Arrow)
    std::vector<DzsSoundEntry> soundEntries; ///< Parsed SOUN entries (when kind == Sound)
};

// Top-Level Asset Representation for .dzs and .dzr files.
class DzsFile : public esfa::interface::ParsedAsset {
public:
    uint32_t chunkCount = 0;                ///< Total number of chunks in file
    std::vector<DzsChunk> chunks;           ///< List of scene definition chunks
};

void RegisterDzs(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
