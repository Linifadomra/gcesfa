#pragma once

/**
 * @file gst.hpp
 *
 * Byte swapper for GST ghost replay files.
 *
 * References:
 *  - GhostPlayer.cpp (receiveGhostPacket)
 */

#include <cstddef>
#include <cstdint>

#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// Packet header (0x04 bytes).
struct GstPacketHeader {
    uint8_t frameIndex = 0;    ///< Frame index
    uint8_t size = 0;          ///< Packet size in bytes, used as the stride
    uint16_t updateFlags = 0;  ///< Which fields follow
};

// Update flags.
enum GstUpdateFlag : uint16_t {
    GstUpdatePosition = 0x0001,     ///< Position, three s16
    GstUpdateRotationX = 0x0002,    ///< Rotation X, one s8
    GstUpdateRotationY = 0x0004,    ///< Rotation Y, one s8
    GstUpdateRotationZ = 0x0008,    ///< Rotation Z, one s8
    GstUpdateAnimName = 0x0010,     ///< Animation name, null terminated string
    GstUpdateAnimFrame = 0x0020,    ///< Animation frame, one s16
    GstUpdateTrackWeight0 = 0x0040, ///< Track weight 0, one s8
    GstUpdateTrackWeight1 = 0x0080, ///< Track weight 1, one s8
    GstUpdateTrackWeight2 = 0x0100, ///< Track weight 2, one s8
    GstUpdateTrackWeight3 = 0x0200, ///< Track weight 3, one s8
    GstUpdateScale = 0x0400,        ///< Scale, three s8
    GstUpdateVelocity = 0x0800,     ///< Velocity, three s8
    GstUpdateAnimRate = 0x1000,     ///< Animation rate, one s8
    GstUpdateAnimHash = 0x2000,     ///< Animation hash, one u32
};

/// Swaps the flag word of every packet and the wider fields it selects, in
/// place.
void SwapGstInPlace(uint8_t* data, size_t size);

void RegisterGst(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
