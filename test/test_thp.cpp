/**
 * @file test_thp.cpp
 *
 * Test suite for the Tecmo Home Production format.
 */

#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <vector>

#include "esfa/esfa.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "gcesfa/context.hpp"
#include "gcesfa/formats/thp.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;

constexpr uint32_t kThpMagic = 0x54485000u;
constexpr uint32_t kFrameHeaderSize = 0x10;
constexpr uint32_t kImageSize = 0x40;
constexpr uint32_t kAudioSamples = 28;
constexpr uint32_t kAudioChannels = 2;
constexpr uint32_t kAudioPadding = 2;

void PatchU32BE(std::vector<uint8_t>& buf, size_t offset, uint32_t value)
{
    buf[offset + 0] = static_cast<uint8_t>((value >> 24) & 0xFF);
    buf[offset + 1] = static_cast<uint8_t>((value >> 16) & 0xFF);
    buf[offset + 2] = static_cast<uint8_t>((value >> 8) & 0xFF);
    buf[offset + 3] = static_cast<uint8_t>(value & 0xFF);
}

std::vector<uint8_t> BuildImage()
{
    std::vector<uint8_t> image;
    PushU16BE(image, 0xFFD8);
    PushU16BE(image, 0xFFE0);
    PushU16BE(image, 0x0004);
    PushU16BE(image, 0x0000);
    PushU16BE(image, 0xFFDA);
    PushU16BE(image, 0x0008);
    PushU32BE(image, 0x0101003F);
    PushU8(image, 0x11);
    PushU8(image, 0xFF);
    PushU8(image, 0x22);
    while (image.size() < kImageSize) {
        PushU8(image, 0);
    }
    return image;
}

std::vector<uint8_t> BuildAudio()
{
    std::vector<uint8_t> audio;
    for (uint32_t i = 0; i < kAudioPadding; ++i) {
        PushU8(audio, 0);
    }

    const uint32_t blocks = (kAudioSamples + 13) / 14;
    const uint32_t channelSize = blocks * 8;
    PushU32BE(audio, channelSize);
    PushU32BE(audio, kAudioSamples);
    for (int i = 0; i < 16; ++i) {
        PushU16BE(audio, 0);
    }
    for (int i = 0; i < 16; ++i) {
        PushU16BE(audio, 0);
    }
    for (int i = 0; i < 4; ++i) {
        PushU16BE(audio, 0);
    }
    for (uint32_t i = 0; i < channelSize * kAudioChannels; ++i) {
        PushU8(audio, 0);
    }
    return audio;
}

struct ThpOffsets {
    size_t firstFrameSize = 0x18;
    size_t firstFrame = 0x28;
    uint32_t frameSize = 0;
    uint32_t firstFrameOffset = 0;
};

ThpOffsets BuildTestThp(std::vector<uint8_t>& buf)
{
    ThpOffsets offsets;

    const std::vector<uint8_t> image = BuildImage();
    const std::vector<uint8_t> audio = BuildAudio();
    offsets.frameSize = kFrameHeaderSize + static_cast<uint32_t>(image.size()) +
                        static_cast<uint32_t>(audio.size());

    PushU32BE(buf, kThpMagic);
    PushU32BE(buf, 0x00010000);
    PushU32BE(buf, offsets.frameSize);
    PushU32BE(buf, kAudioSamples);
    PushFloatBE(buf, 30.0f);
    PushU32BE(buf, 2);
    PushU32BE(buf, offsets.frameSize);
    PushU32BE(buf, offsets.frameSize * 2);
    PushU32BE(buf, 0x30);
    PushU32BE(buf, 0);
    PushU32BE(buf, 0);
    PushU32BE(buf, 0);

    PushU32BE(buf, 2);
    for (uint32_t i = 0; i < 16; ++i) {
        PushU8(buf, i < 2 ? static_cast<uint8_t>(i) : static_cast<uint8_t>(0xFF));
    }
    PushU32BE(buf, 320);
    PushU32BE(buf, 240);
    PushU32BE(buf, 0);
    PushU32BE(buf, kAudioChannels);
    PushU32BE(buf, 32000);
    PushU32BE(buf, 0);
    PushU32BE(buf, 0);

    offsets.firstFrameOffset = static_cast<uint32_t>(buf.size());
    PatchU32BE(buf, offsets.firstFrame, offsets.firstFrameOffset);
    assert(buf.size() == offsets.firstFrameOffset);

    for (uint32_t frame = 0; frame < 2; ++frame) {
        PushU32BE(buf, offsets.frameSize);
        PushU32BE(buf, frame == 0 ? 0 : offsets.frameSize);
        PushU32BE(buf, static_cast<uint32_t>(image.size()));
        PushU32BE(buf, static_cast<uint32_t>(audio.size()));
        buf.insert(buf.end(), image.begin(), image.end());
        buf.insert(buf.end(), audio.begin(), audio.end());
    }

    return offsets;
}

std::shared_ptr<gcesfa::formats::ThpFile> Parse(const std::vector<uint8_t>& bytes)
{
    esfa::interface::Registry registry;
    gcesfa::formats::RegisterThp(registry);

    esfa::Processor processor(registry);
    std::any ctx = gcesfa::GcContext{&registry};
    auto stream = std::make_shared<esfa::stream::MemoryStream>(bytes);
    esfa::interface::AssetMeta meta{"thp", 0, static_cast<uint32_t>(bytes.size()), {}};
    return std::dynamic_pointer_cast<gcesfa::formats::ThpFile>(
        processor.ParseAsset("thp", stream, meta, ctx, esfa::bit::Endianness::Big));
}

} // namespace

int main()
{
    std::vector<uint8_t> bytes;
    const ThpOffsets offsets = BuildTestThp(bytes);

    const auto file = Parse(bytes);
    assert(file != nullptr);
    assert(file->header.magic == kThpMagic);
    assert(file->header.version == 0x00010000);
    assert(file->header.frameRate > 29.9f && file->header.frameRate < 30.1f);
    assert(file->header.numFrames == 2);
    assert(file->header.firstFrameSize == offsets.frameSize);
    assert(file->header.firstFrameOffset == offsets.firstFrameOffset);

    assert(file->components.numComponents == 2);
    assert(file->components.componentTypes[0] == 0);
    assert(file->components.componentTypes[1] == 1);
    assert(file->video.width == 320);
    assert(file->video.height == 240);
    assert(file->HasAudio());
    assert(file->audio.channels == kAudioChannels);
    assert(file->audio.sampleRate == 32000);

    assert(file->frames.size() == 2);
    const gcesfa::formats::ThpFrame& frame = file->frames[0];
    assert(frame.offset == offsets.firstFrameOffset);
    assert(frame.size == offsets.frameSize);
    assert(frame.imageOffset == offsets.firstFrameOffset + kFrameHeaderSize);
    assert(frame.imageSize == kImageSize);
    assert(frame.audioDataOffset ==
           frame.imageOffset + frame.imageSize + kAudioPadding + 0x50);
    assert(frame.audioSize == kAudioPadding + 0x50 + 2 * 8 * 2);
    assert(frame.audioHeader.numSamples == kAudioSamples);
    assert(frame.audioHeader.channelSize == 16);
    assert(frame.audioHeader.ChannelBytes() == 16);
    assert(file->frames[1].offset == offsets.firstFrameOffset + offsets.frameSize);

    const std::vector<uint8_t> jpeg = file->FrameJpeg(0);
    assert(jpeg.size() < kImageSize);
    assert(jpeg[0] == 0xFF && jpeg[1] == 0xD8);
    assert(jpeg[jpeg.size() - 2] == 0xFF && jpeg[jpeg.size() - 1] == 0xD9);
    assert(file->FrameJpeg(2).empty());

    std::cout << "test_thp: ok (" << file->frames.size() << " frames, "
              << file->video.width << "x" << file->video.height << ")" << std::endl;
    return 0;
}
