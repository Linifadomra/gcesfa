#pragma once

/**
 * @file baa.hpp
 *
 * Data model for the JAudio2 BAA (.baa) audio archive format.
 *
 * References:
 *  - JSystem JAudio2 (JAUAudioArcInterpreter.cpp)
 *  - Twilight Princess Z2AudioLib (Z2AudioArcLoader.cpp, 'bfca' extension)
 *
 * A stream of FourCC commands between the 'AA_<' and '>_AA' tags, followed by the
 * sub-blobs their offset arguments point at. Only the command stream is swapped,
 * so the file length and every offset stay valid.
 *
 * All multi-byte integers in file streams are big-endian.
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// Audio Archive Command Entry (FourCC tag plus its arguments).
struct BaaCommand {
    uint32_t tag = 0;                   ///< FourCC command tag, host order
    std::array<uint32_t, 3> args{};     ///< Word arguments: file offsets and bank indices
    std::array<uint8_t, 4> byteArgs{};  ///< Byte arguments, used by 'sect' only
    uint32_t argCount = 0;              ///< Argument count, words or bytes
    bool byteArguments = false;         ///< True when the arguments are single bytes
};

// Top-Level Asset Representation for .baa files.
class BaaFile : public esfa::interface::ParsedAsset {
public:
    uint32_t magic = 0x41415F3C;        ///< Magic identifier 'AA_<'
    uint32_t terminator = 0x3E5F4141;   ///< Command stream terminator '>_AA'
    uint32_t payloadOffset = 0;         ///< Offset just past the terminator
    std::vector<BaaCommand> commands;   ///< Command stream entries in file order
    std::vector<uint8_t> payload;       ///< Sub-blob bytes, copied through unmodified
};

void RegisterBaa(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
