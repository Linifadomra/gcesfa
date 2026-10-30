#pragma once

/**
 * @file baa.hpp
 *
 * Data model for the JAudio2 BAA (.baa) audio archive format.
 *
 * References:
 *  - JSystem JAudio2 (JAUAudioArcInterpreter.cpp)
 *  - Twilight Princess Z2AudioLib (Z2AudioArcLoader.cpp, Z2FxLineMgr.cpp)
 *  - vgmstream (src/meta/jaudio.c)
 */

#include <array>
#include <cstddef>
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

// Audio sub-bank declared by a command of the BAA stream.
struct BaaSubBank {
    bool waveSystem = false;            ///< True for a WSYS blob, false for an IBNK blob
    uint32_t id = 0;                    ///< Virtual bank id
    uint32_t offset = 0;                ///< Blob offset inside the BAA file
    uint32_t size = 0;                  ///< Blob size
};

// Top-Level Asset Representation for .baa files.
class BaaFile : public esfa::interface::ParsedAsset {
public:
    uint32_t magic = 0x41415F3C;        ///< Magic identifier 'AA_<'
    uint32_t terminator = 0x3E5F4141;   ///< Command stream terminator '>_AA'
    uint32_t payloadOffset = 0;         ///< Offset just past the terminator
    std::vector<BaaCommand> commands;   ///< Command stream entries
    std::vector<BaaSubBank> subBanks;   ///< Audio sub-banks
    std::vector<uint8_t> payload;       ///< Sub-blob bytes
};

/// Builds a BNK container holding the WSYS and IBNK sub-banks of an archive.
std::vector<uint8_t> BuildBnkContainer(const BaaFile& baa);

// Reverb / FX line configuration single channel record (0x18 bytes).
struct Z2FxLineConfigSingle {
    uint8_t mode = 0;               ///< FX mode / enable flag
    uint8_t inputBus = 0;           ///< Input bus send table index
    uint8_t outputBus = 0;          ///< Output bus send table index
    uint8_t delayBufferSize = 0;    ///< Delay buffer size factor (in units of 0xA0 bytes)
    int16_t primaryGain = 0;        ///< Primary feedback / wet gain
    int16_t secondaryGain = 0;      ///< Secondary feedback gain
    std::array<int16_t, 8> filterCoeffs{}; ///< 8-tap IIR/FIR filter coefficients
};

// Full Dual-channel Reverb / FX line configuration (0x30 bytes) stored inside 'bfca' RARC.
struct Z2FxLineConfig {
    Z2FxLineConfigSingle lineA;     ///< Left / primary line stereo configuration (0x18 bytes)
    Z2FxLineConfigSingle lineB;     ///< Right / secondary line stereo configuration (0x18 bytes)
};

// Swaps the RARC container of a 'bfca' audio archive in place.
void SwapBfcaInPlace(uint8_t* data, size_t size, bool dataIsBigEndian = true);

void RegisterBaa(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
