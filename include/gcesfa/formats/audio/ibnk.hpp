#pragma once

/**
 * @file ibnk.hpp
 *
 * In place byte swapper for the JAudio2 IBNK instrument bank blob, which a .baa archive
 * wraps at a hardcoded offset. For now, only version 1 banks are handled.
 *
 * References:
 *  - JSystem JAudio2 (JASBNKParser.cpp, JASBNKParser.h)
 */

#include <cstddef>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

constexpr uint32_t kIbnkMagic = 0x49424E4Bu;    ///< Magic identifier 'IBNK' (0x49424E4B)
constexpr uint32_t kIbnkVersion = 1u;           ///< The only instrument bank version this swapper handles

// IBNK File Header (0x20 bytes).
struct IbnkFileHeader {
    uint32_t magic = 0;                     ///< Magic identifier 'IBNK'
    uint32_t size = 0;                      ///< Blob size in bytes, understated by a few banks
    uint32_t id = 0;                        ///< Global bank identifier
    uint32_t version = 0;                   ///< Format version, 1 here
    uint8_t padding[0x10] = {0};            ///< Header padding, read as bytes and never reordered
};

// IBNK Chunk Header (0x08 bytes), the first at blob offset 0x20.
struct IbnkChunk {
    uint32_t tag = 0;                       ///< Chunk tag, ENVT OSCT RAND SENS INST PMAP PERC or LIST
    uint32_t size = 0;                      ///< Payload size in bytes
};

// IBNK Oscillator Record (0x1C bytes), one per entry of the OSCT chunk.
struct IbnkOscillator {
    uint32_t magic = 0;                     ///< Magic identifier 'Osci'
    uint8_t target = 0;                     ///< Modulation target, read as a byte and never reordered, followed by three padding bytes
    float rate = 0.0f;                      ///< Modulation rate
    uint32_t attackOffset = 0;              ///< Byte offset of the attack envelope in the ENVT payload
    uint32_t releaseOffset = 0;             ///< Byte offset of the release envelope in the ENVT payload
    float scale = 0.0f;                     ///< Output scale
    float vertex = 0.0f;                    ///< Output vertex
};

// IBNK Velocity Region (0x10 bytes).
struct IbnkVelocityMap {
    uint32_t highVelocity = 0;              ///< Upper velocity bound, carried in the most significant byte
    uint32_t waveId = 0;                    ///< Wave identifier, carried in the low half of the word
    float volume = 0.0f;                    ///< Region volume
    float pitch = 0.0f;                     ///< Region pitch
};

// IBNK Key Region (0x08 bytes), followed by one velocity region per region.
struct IbnkKeymap {
    uint32_t highKey = 0;                   ///< Upper key bound, carried in the most significant byte
    uint32_t velocityRegionCount = 0;       ///< Number of velocity regions that follow
};

// IBNK Instrument Record, variable length, reached through the LIST offset table.
struct IbnkInstrument {
    uint32_t magic = 0;                     ///< Magic identifier 'Inst'
    uint32_t oscillatorCount = 0;           ///< Number of OSCT indices that follow, then an effect count and its indices, the key regions, and the volume and pitch
};

// IBNK Percussion Record, variable length, reached through the LIST offset table.
struct IbnkPercussion {
    uint32_t magic = 0;                     ///< Magic identifier 'Perc'
    uint32_t keyCount = 0;                  ///< Number of key offsets that follow, zero where the key is unused
};

// IBNK Percussion Key Record, variable length, reached through a percussion offset table.
struct IbnkPercussionMap {
    uint32_t magic = 0;                     ///< Magic identifier 'Pmap'
    float volume = 0.0f;                    ///< Key volume
    float pitch = 0.0f;                     ///< Key pitch
    uint8_t pan = 0;                        ///< Stereo pan, read as a byte and never reordered, followed by one padding byte
    uint16_t release = 0;                   ///< Release time
    uint32_t oscillatorCount = 0;           ///< Number of OSCT indices that follow, then a velocity region count and its regions
};

// Resolved key region of an instrument program.
struct IbnkKeyRegion {
    size_t velocityOffset = 0;
    uint8_t highKey = 0;                    ///< Upper key bound
    int waveId = -1;                        ///< Wave id of the first velocity region
    float volume = 1.0f;                    ///< Region volume
    float pitch = 1.0f;                     ///< Region pitch
};

// Resolved percussion key of a drum program.
struct IbnkDrum {
    size_t velocityOffset = 0;
    size_t mapOffset = 0;
    bool present = false;                   ///< False when the key has no Pmap record
    uint16_t waveId = 0;                    ///< Wave id of the first velocity region
    float volume = 1.0f;                    ///< Key volume
    float pitch = 1.0f;                     ///< Key pitch
    float pan = 0.5f;                       ///< Stereo pan, 0 left to 1 right
    uint16_t release = 0;                   ///< Release time
};

// Instrument bank program, either a key-mapped instrument or a drum kit.
struct IbnkProgram {
    size_t offset = 0;
    std::vector<uint32_t> oscillators;
    bool percussion = false;                ///< True when built from a Perc record
    std::vector<IbnkKeyRegion> keyRegions;  ///< Key regions in file order
    std::vector<IbnkDrum> drums;            ///< Drum keys indexed by note
};

struct IbnkEnvelopePoint {
    int16_t mode;
    int16_t time;
    int16_t value;
};

// Top-Level Asset Representation for IBNK blobs.
class IbnkFile : public esfa::interface::ParsedAsset {
public:
    size_t programTableOffset = 0;
    size_t envelopeOffset = 0;
    size_t oscillatorOffset = 0;
    std::vector<IbnkOscillator> oscillators;
    std::vector<IbnkEnvelopePoint> envelope;
    IbnkFileHeader header;                  ///< File header
    std::vector<IbnkProgram> programs;      ///< Programs in LIST order
    std::vector<uint8_t> data;              ///< Blob bytes
};

/// Swaps every scalar field of an embedded IBNK blob in place without changing its size.
/// The size must be the real extent of the blob, such as the distance to whatever the
/// containing archive stores next, because a few banks understate it in their header.
/// Throws std::runtime_error on a bad magic, a version other than 1, or any access that
/// would leave the blob.
void SwapIbnkInPlace(uint8_t* data, size_t size, bool dataIsBigEndian = true);

void RegisterIbnk(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
