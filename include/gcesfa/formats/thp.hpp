#pragma once

/**
 * @file thp.hpp
 *
 * Data model and reader/writer for Tecmo Home Production (.thp) video format.
 *
 * References:
 *  - https://www.lumasworkshop.com/wiki/THP_(File_Format)
 */

#include <cstddef>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// THP Header (0x30 bytes).
struct ThpHeader {
    uint32_t magic = 0;                  ///< Magic "THP0" in ASCII
    uint32_t version = 0;                ///< Version number
    uint32_t maxFrameSize = 0;           ///< Maximum Frame data size
    uint32_t maxAudioSamples = 0;        ///< Max no. of Audio Samples
    float frameRate = 0.0f;              ///< Frame Rate
    uint32_t numFrames = 0;              ///< Total number of frames
    uint32_t firstFrameSize = 0;         ///< Length of the first frame
    uint32_t allFramesSize = 0;          ///< Length of ALL frames
    uint32_t componentsOffset = 0;       ///< Offset to components
    uint32_t frameOffsetsOffset = 0;     ///< Offset to FrameOffsetData
    uint32_t firstFrameOffset = 0;       ///< First frame offset
    uint32_t lastFrameOffset = 0;        ///< Last frame offset
};

// THP Component Info Header (0x14 bytes).
struct ThpCompInfo {
    uint32_t numComponents = 0;          ///< Number of components in this frame. Max is 16
    uint8_t componentTypes[16] = {};     ///< Component types (0 = video, 1 = audio, -1 = none)
};

// THP Video Info (0x0C bytes).
struct ThpVideoInfo {
    uint32_t width = 0;                  ///< Video width in pixels
    uint32_t height = 0;                 ///< Video height in pixels
    uint32_t videoType = 0;              ///< Video format: 0 = Non-interlaced, 1 = Interlaced
};

// THP Audio Info (0x10 bytes).
struct ThpAudioInfo {
    uint32_t channels = 0;               ///< Number of audio channels (0-2)
    uint32_t sampleRate = 0;             ///< Audio sample rate
    uint32_t numSamples = 0;             ///< Number of samples played
    uint32_t numTracks = 0;              ///< Number of tracks
};

// THP Frame Header (0x0C bytes without audio, 0x10 bytes with audio).
struct ThpFrameHeader {
    uint32_t nextSize = 0;               ///< Size of next frame
    uint32_t prevSize = 0;               ///< Size of previous frame
    uint32_t imageSize = 0;              ///< Size of current frame
    uint32_t audioSize = 0;              ///< Size of audio (if there is audio in the frame)
};

// THP Audio Header (0x50 bytes).
struct ThpAudioHeader {
    uint32_t channelSize = 0;            ///< Channel size
    uint32_t numSamples = 0;             ///< Number of ADPCM samples
    int16_t lCoef[8][2] = {};            ///< Left channel coefficients
    int16_t rCoef[8][2] = {};            ///< Right channel coefficients
    int16_t lPrev1 = 0;                  ///< Left channel previous 1
    int16_t lPrev2 = 0;                  ///< Left channel previous 2
    int16_t rPrev1 = 0;                  ///< Right channel previous 1
    int16_t rPrev2 = 0;                  ///< Right channel previous 2

    size_t ChannelBytes() const { return ((numSamples + 13) / 14) * 8; }
};

// THP Movie Frame.
struct ThpFrame {
    uint32_t offset = 0;                 ///< Frame header offset
    uint32_t size = 0;                   ///< Frame size in bytes
    uint32_t imageOffset = 0;            ///< Offset of the JPEG image data
    uint32_t imageSize = 0;              ///< Size of the JPEG image data
    uint32_t audioDataOffset = 0;        ///< Offset of the ADPCM data
    uint32_t audioSize = 0;              ///< Size of the audio block
    ThpAudioHeader audioHeader;          ///< Audio block header
    std::vector<uint8_t> imageBytes;     ///< Raw JPEG frame payload for export
    std::vector<uint8_t> audioBytes;     ///< Raw ADPCM audio block for export
};

struct ThpFile : esfa::interface::ParsedAsset {
    ThpHeader header;                    ///< Container header
    ThpCompInfo components;              ///< Component table
    ThpVideoInfo video;                  ///< Video component info
    ThpAudioInfo audio;                  ///< Audio component info
    std::vector<ThpFrame> frames;        ///< Movie frames
    std::vector<uint8_t> data;           ///<@nodoc

    bool HasAudio() const { return audio.channels > 0; }

    std::vector<uint8_t> FrameJpeg(uint32_t index) const;
};

void RegisterThp(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
