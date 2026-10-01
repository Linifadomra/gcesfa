#pragma once

/**
 * @file bas.hpp
 *
 * JAudio2 sound animation table (.bas)
 *
 * References:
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

struct BasSound {
    uint32_t soundId = 0;
    float noteOnTime = 0.0f;
    float noteOffTime = 0.0f;
    float basePitch = 0.0f;
    uint32_t flags = 0;
    std::array<uint8_t, 8> params = {};
    uint32_t reserved = 0;
};

class BasFile : public esfa::interface::ParsedAsset {
public:
    uint16_t numSounds = 0;
    uint16_t padding = 0;
    uint32_t control = 0;
    std::vector<BasSound> sounds;
    std::vector<uint8_t> tail;
};

void RegisterBas(esfa::interface::Registry& registry);

/// Swaps a BAS sound animation table in place without changing its size or layout.
void SwapBasInPlace(uint8_t* data, size_t size);

} // namespace gcesfa::formats
