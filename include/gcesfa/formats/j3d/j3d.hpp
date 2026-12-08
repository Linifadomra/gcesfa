#pragma once

/** @nodoc */

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace gcesfa::formats {

struct J3DAnimBlock {
    uint32_t tag = 0;
    uint32_t declaredSize = 0;
    uint8_t loopMode = 0;
    uint16_t duration = 0;
    bool hasHeader = false;
    std::vector<uint8_t> payload;
};

struct J3DAnimContainer {
    uint32_t magic1 = 0x4A334431u;
    uint32_t magic2 = 0;
    std::array<uint8_t, 16> svnRevision{};
    std::vector<J3DAnimBlock> blocks;
};

bool ParseJ3DAnimContainer(const uint8_t* data, size_t size, J3DAnimContainer& out);
bool SerializeJ3DAnimContainer(const J3DAnimContainer& container, std::vector<uint8_t>& out);

void SwapJ3DBlockInPlace(uint32_t tag, uint8_t* payload, size_t payloadSize);
void SwapJ3DFileInPlace(uint8_t* data, size_t size);

} // namespace gcesfa::formats
