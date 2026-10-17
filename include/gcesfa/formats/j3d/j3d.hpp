#pragma once

/**
 * @file j3d.hpp
 *
 * Shared data structures for J3D formats.
 */

#include <cstddef>
#include <cstdint>
#include "gcesfa/utils/endian_utils.hpp"

namespace gcesfa::formats {

// Mode of storing animation curve tangents.
enum class J3dTangentMode : uint16_t {
    Symmetric = 0x00,                      ///< One tangent value is stored, used for both incoming and outgoing tangents
    PieceWise = 0x01                       ///< Two tangent values are stored, incoming and outgoing tangents respectively
};

// Keyframe Animation Track Descriptor (0x06 bytes).
struct J3dKeyTrack {
    uint16_t count = 0;                    ///< Number of keyframes in the track
    uint16_t index = 0;                    ///< Index of the first piece of keyframe data
    uint16_t tangentMode = 0;              ///< Tangent mode / type

    static J3dKeyTrack FromBE(const uint8_t* p) {
        return { utils::ReadBE16(p), utils::ReadBE16(p + 2), utils::ReadBE16(p + 4) };
    }
};

// Full-Key Joint Animation Track Descriptor (0x04 bytes).
struct J3dFullTrack {
    uint16_t count = 0;                    ///< Keyframe count
    uint16_t offset = 0;                   ///< Index into value table

    static J3dFullTrack FromBE(const uint8_t* p) {
        return { utils::ReadBE16(p), utils::ReadBE16(p + 2) };
    }
};

// 9-Axis Joint Transformation Animation Entry (Scale, Rotation, Translation for X, Y, Z).
template <typename TrackType>
struct J3dJointEntryBase {
    TrackType xScale;                      ///< Scale of the X coordinate
    TrackType xRot;                        ///< Rotation of the X coordinate
    TrackType xTrans;                      ///< Translation of the X coordinate
    TrackType yScale;                      ///< Scale of the Y coordinate
    TrackType yRot;                        ///< Rotation of the Y coordinate
    TrackType yTrans;                      ///< Translation of the Y coordinate
    TrackType zScale;                      ///< Scale of the Z coordinate
    TrackType zRot;                        ///< Rotation of the Z coordinate
    TrackType zTrans;                      ///< Translation of the Z coordinate
};

void SwapJ3DBlockInPlace(uint32_t tag, uint8_t* payload, size_t payloadSize);

} // namespace gcesfa::formats
