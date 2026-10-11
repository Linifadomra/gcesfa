#pragma once

/**
 * @file bas.hpp
 *
 * BAS (Binary Animation Sound) files list the sound effects to play at frames
 * of a BCK animation of the same name.
 *
 * References:
 *  - https://www.lumasworkshop.com/wiki/BAS_(File_Format)
 *  - JSystem JAudio2 (JAUSoundAnimator.hpp)
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

constexpr uint32_t kBasHeaderSize = 0x08u;
constexpr uint32_t kBasSoundSize = 0x20u;

// Sound entry (0x20 bytes, including padding).
struct BasSound {
    uint32_t soundId = 0;        ///< Sound ID
    float startFrame = 0.0f;     ///< Start frame
    float endFrame = 0.0f;       ///< End frame
    float pitch = 0.0f;          ///< Pitch
    uint32_t flags = 0;          ///< Flags, bit 6 is use end frame
    uint8_t volume = 0;          ///< Volume
    uint8_t pitchFactor = 0;     ///< Pitch factor
    uint8_t loopCount = 0;       ///< Loop count
    uint8_t panning = 0;         ///< Panning
    uint8_t volumeFactor = 0;    ///< Volume factor
    uint8_t repeatInterval = 0;  ///< Repeat interval
    uint8_t unknown1A = 0;       ///< Unknown
    uint8_t padding = 0;         ///< Padding to align the trailing word
    uint32_t unknown1C = 0;      ///< Unknown
};

class BasFile : public esfa::interface::ParsedAsset {
public:
    uint16_t numSounds = 0;             ///< Number of sound entries
    uint16_t padding = 0;               ///< Alignment padding
    uint32_t control = 0;               ///< Control / flags word
    std::vector<BasSound> sounds;       ///< Sound animation entries
    std::vector<uint8_t> tail;          ///< Trailing bytes after the last entry
};

void RegisterBas(esfa::interface::Registry& registry);

/// Swaps a BAS sound animation table in place without changing its size or layout.
void SwapBasInPlace(uint8_t* data, size_t size);

} // namespace gcesfa::formats
