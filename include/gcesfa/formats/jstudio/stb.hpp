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
 * All multi-byte integers in file streams are big-endian. The 'STB\0' signature
 * is reversed on export so the runtime, which compares it as a native u32, matches.
 */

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

constexpr uint16_t kStbByteOrderMark = 0xFEFFu;           ///< Byte order mark at offset 0x04

/**
 * Whole-file payload. STB is swapped in place rather than decomposed into a
 * model, so the block structure is walked during the swap and not retained.
 */
class StbFile : public esfa::interface::ParsedAsset {
public:
    std::vector<uint8_t> data;              ///< Complete file image, swapped in place
};

void RegisterStb(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
