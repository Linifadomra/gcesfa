#pragma once

/** @nodoc */

#include <cstddef>
#include <cstdint>

namespace gcesfa::formats {

void SwapJ3DBlockInPlace(uint32_t tag, uint8_t* payload, size_t payloadSize);

} // namespace gcesfa::formats
