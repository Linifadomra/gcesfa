#pragma once

/**
 * @file stb.hpp
 *
 * In place byte swapper for JSystem JStudio STB script files.
 *
 * References:
 *  - JSystem / JStudio / stb-data.h
 *  - https://pikmintkb.com/wiki/STB_file
 *
 * All multi-byte integers in file streams are big-endian.
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

constexpr uint32_t kStbBlockSound = 0x4A534E44u;          ///< 'JSND'
constexpr uint32_t kStbBlockActor = 0x4A414354u;          ///< 'JACT'
constexpr uint32_t kStbBlockAmbientLight = 0x4A41424Cu;   ///< 'JABL'
constexpr uint32_t kStbBlockCamera = 0x4A434D52u;         ///< 'JCMR'
constexpr uint32_t kStbBlockFog = 0x4A464F47u;            ///< 'JFOG'
constexpr uint32_t kStbBlockLight = 0x4A4C4954u;          ///< 'JLIT'
constexpr uint32_t kStbBlockMessage = 0x4A4D5347u;        ///< 'JMSG'
constexpr uint32_t kStbBlockParticle = 0x4A505443u;       ///< 'JPTC'
constexpr uint32_t kStbBlockFunctionValue = 0x4A465642u;  ///< 'JFVB'
constexpr uint32_t kStbBlockControl = 0x4A435442u;        ///< 'JCTB'

constexpr uint16_t kStbByteOrderMark = 0xFEFFu;

// STB target descriptor (0x10 bytes at file offset 0x10).
struct StbTarget {
    std::array<char, 8> name{};             ///< Always (?) "jstudio"
    std::array<uint16_t, 3> unknown08{};    ///< Unknown block
    uint16_t targetVersion = 0;             ///< JStudio target version (6 in Twilight Princess)
};

// STB File Header (0x20 bytes).
struct StbHeader {
    std::array<char, 4> signature{};        ///< Magic identifier 'STB\0'
    uint16_t byteOrder = kStbByteOrderMark; ///< Byte order mark, 0xFEFF
    uint16_t version = 0;                   ///< STB format version
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockCount = 0;                ///< Number of blocks following the header
    StbTarget target;                       ///< Target runtime descriptor
};

// STB content block (0x08 byte header plus payload).
struct StbBlock {
    uint32_t size = 0;                      ///< Total block size in bytes, including this header
    uint32_t type = 0;                      ///< Block type FourCC
    std::vector<uint8_t> payload;           ///< Block body after the size and type words
};

class StbFile : public esfa::interface::ParsedAsset {
public:
    StbHeader header;
    std::vector<StbBlock> blocks;
};

void RegisterStb(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
