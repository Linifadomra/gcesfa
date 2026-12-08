/**
 * @file thp.cpp
 *
 * Parser and exporter for Tecmo Home Production (.thp) video format.
 *
 * References:
 *  - https://www.lumasworkshop.com/wiki/THP_(File_Format)
 */

#include "gcesfa/formats/thp.hpp"
#include "gcesfa/utils/endian_utils.hpp"
#include "gcesfa/utils/writer_utils.hpp"
#include "gcesfa/logger.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"

namespace {

constexpr uint32_t kThpMagic            = 0x54485000u;
constexpr size_t   kHeaderSize          = 0x30;
constexpr size_t   kHeaderMagic         = 0x00;
constexpr size_t   kHeaderVersion       = 0x04;
constexpr size_t   kHeaderMaxFrameSize  = 0x08;
constexpr size_t   kHeaderMaxAudio      = 0x0C;
constexpr size_t   kHeaderFrameRate     = 0x10;
constexpr size_t   kHeaderNumFrames     = 0x14;
constexpr size_t   kHeaderFirstSize     = 0x18;
constexpr size_t   kHeaderAllFramesSize = 0x1C;
constexpr size_t   kHeaderComponents    = 0x20;
constexpr size_t   kHeaderFrameOffsets  = 0x24;
constexpr size_t   kHeaderFirstFrame    = 0x28;
constexpr size_t   kHeaderLastFrame     = 0x2C;

constexpr size_t   kCompInfoSize        = 0x14;
constexpr size_t   kCompTypes           = 0x04;
constexpr size_t   kVideoInfoSize       = 0x0C;
constexpr size_t   kAudioInfoSize       = 0x10;
constexpr uint8_t  kComponentVideo      = 0;
constexpr uint8_t  kComponentAudio      = 1;
constexpr uint32_t kMaxComponents       = 16;

constexpr size_t   kFrameHeaderSize     = 0x0C;
constexpr size_t   kFrameAudioSize      = 0x10;
constexpr size_t   kAudioHeaderSize     = 0x50;
constexpr size_t   kAudioChannelSize    = 0x00;
constexpr size_t   kAudioNumSamples     = 0x04;
constexpr size_t   kAudioLeftCoef       = 0x08;
constexpr size_t   kAudioRightCoef      = 0x28;
constexpr size_t   kAudioLeftPrev       = 0x48;
constexpr size_t   kAudioRightPrev      = 0x4C;
constexpr size_t   kAudioMaxSamples     = 0x10000;
constexpr int32_t  kAudioPaddingSearch  = 0x20;
constexpr size_t   kAudioStrideSlack    = 0x100;
constexpr size_t   kAudioTailSlack      = 0x40;
constexpr uint32_t kMaxFrames           = 0x40000;

using gcesfa::utils::ReadBE16;
using gcesfa::utils::ReadBE32;

static void SwapU32(uint8_t* data, size_t offset) {
    uint32_t value = ReadBE32(data + offset);
    std::memcpy(data + offset, &value, sizeof(value));
}

static void SwapS16(uint8_t* data, size_t offset) {
    uint16_t value = ReadBE16(data + offset);
    std::memcpy(data + offset, &value, sizeof(value));
}

static void SwapF32(uint8_t* data, size_t offset) {
    uint32_t temp = ReadBE32(data + offset);
    std::memcpy(data + offset, &temp, sizeof(temp));
}

void ParseComponents(gcesfa::formats::ThpFile& file)
{
    const uint8_t* data = file.data.data();
    const size_t size = file.data.size();
    const size_t offset = file.header.componentsOffset;
    if (offset > size || size - offset < kCompInfoSize) {
        return;
    }

    file.components.numComponents = ReadBE32(data + offset);
    const uint32_t count = std::min(file.components.numComponents, kMaxComponents);
    for (uint32_t i = 0; i < kMaxComponents; ++i) {
        file.components.componentTypes[i] =
            i < count ? data[offset + kCompTypes + i] : static_cast<uint8_t>(0xFF);
    }

    size_t body = offset + kCompInfoSize;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t type = file.components.componentTypes[i];
        if (type == kComponentVideo) {
            if (body > size || size - body < kVideoInfoSize) {
                return;
            }
            file.video.width = ReadBE32(data + body + 0x00);
            file.video.height = ReadBE32(data + body + 0x04);
            file.video.videoType = ReadBE32(data + body + 0x08);
            body += kVideoInfoSize;
        } else if (type == kComponentAudio) {
            if (body > size || size - body < kAudioInfoSize) {
                return;
            }
            file.audio.channels = ReadBE32(data + body + 0x00);
            file.audio.sampleRate = ReadBE32(data + body + 0x04);
            file.audio.numSamples = ReadBE32(data + body + 0x08);
            file.audio.numTracks = ReadBE32(data + body + 0x0C);
            body += kAudioInfoSize;
        }
    }
}

bool ReadAudioHeader(const uint8_t* data, size_t size, size_t offset,
                     gcesfa::formats::ThpAudioHeader& header)
{
    if (offset > size || size - offset < kAudioHeaderSize) {
        return false;
    }

    const uint8_t* p = data + offset;
    header.channelSize = ReadBE32(p + kAudioChannelSize);
    header.numSamples = ReadBE32(p + kAudioNumSamples);
    if (header.numSamples == 0 || header.numSamples > kAudioMaxSamples) {
        return false;
    }

    for (size_t i = 0; i < 8; ++i) {
        header.lCoef[i][0] = static_cast<int16_t>(ReadBE16(p + kAudioLeftCoef + i * 4));
        header.lCoef[i][1] = static_cast<int16_t>(ReadBE16(p + kAudioLeftCoef + i * 4 + 2));
        header.rCoef[i][0] = static_cast<int16_t>(ReadBE16(p + kAudioRightCoef + i * 4));
        header.rCoef[i][1] = static_cast<int16_t>(ReadBE16(p + kAudioRightCoef + i * 4 + 2));
    }

    header.lPrev1 = static_cast<int16_t>(ReadBE16(p + kAudioLeftPrev));
    header.lPrev2 = static_cast<int16_t>(ReadBE16(p + kAudioLeftPrev + 2));
    header.rPrev1 = static_cast<int16_t>(ReadBE16(p + kAudioRightPrev));
    header.rPrev2 = static_cast<int16_t>(ReadBE16(p + kAudioRightPrev + 2));
    return true;
}

bool MatchesAudioBlock(const uint8_t* data, size_t size, size_t frameEnd, size_t at,
                       uint32_t channels, bool strict, gcesfa::formats::ThpAudioHeader& header)
{
    if (!ReadAudioHeader(data, size, at, header)) {
        return false;
    }

    const size_t blocks = header.ChannelBytes();
    const size_t stride = header.channelSize != 0 ? header.channelSize : blocks;
    if (stride < blocks || stride > blocks * channels + kAudioStrideSlack) {
        return false;
    }

    const size_t end = at + kAudioHeaderSize + blocks * channels;
    if (end > size || end > frameEnd + kAudioTailSlack) {
        return false;
    }
    if (strict && end + kAudioTailSlack < frameEnd) {
        return false;
    }
    return true;
}

void ParseAudioBlock(const uint8_t* data, size_t size, size_t frameEnd, size_t imageEnd,
                     uint32_t audioSize, uint32_t channels, gcesfa::formats::ThpFrame& frame)
{
    const int64_t base = static_cast<int64_t>(imageEnd);
    for (bool strict : {true, false}) {
        for (int32_t step = 0; step <= kAudioPaddingSearch; ++step) {
            for (int32_t sign = 1; sign >= -1; sign -= 2) {
                if (step == 0 && sign < 0) {
                    continue;
                }

                const int64_t at = base + step * sign;
                if (at < 0) {
                    continue;
                }

                gcesfa::formats::ThpAudioHeader header;
                if (!MatchesAudioBlock(data, size, frameEnd, static_cast<size_t>(at), channels,
                                       strict, header)) {
                    continue;
                }

                frame.audioDataOffset = static_cast<uint32_t>(at + kAudioHeaderSize);
                frame.audioSize = audioSize;
                frame.audioHeader = header;
                return;
            }
        }
    }
}

void ParseFrames(gcesfa::formats::ThpFile& file)
{
    const uint8_t* data = file.data.data();
    const size_t size = file.data.size();
    const uint32_t channels = file.audio.channels >= 2 ? 2 : 1;
    const uint32_t frameCount = std::min(file.header.numFrames, kMaxFrames);
    const size_t headerSize = file.HasAudio() ? kFrameAudioSize : kFrameHeaderSize;

    size_t offset = file.header.firstFrameOffset;
    uint32_t frameSize = file.header.firstFrameSize;

    file.frames.reserve(frameCount);
    for (uint32_t i = 0; i < frameCount; ++i) {
        if (offset > size || size - offset < headerSize || frameSize < headerSize) {
            break;
        }

        const uint32_t nextSize = ReadBE32(data + offset + 0x00);
        const uint32_t imageSize = ReadBE32(data + offset + 0x08);
        const size_t imageOffset = offset + headerSize;
        if (imageSize > size - imageOffset) {
            break;
        }

        gcesfa::formats::ThpFrame frame;
        frame.offset = static_cast<uint32_t>(offset);
        frame.size = frameSize;
        frame.imageOffset = static_cast<uint32_t>(imageOffset);
        frame.imageSize = imageSize;

        if (file.HasAudio()) {
            const size_t frameEnd = std::min<size_t>(size, offset + frameSize);
            ParseAudioBlock(data, size, frameEnd, imageOffset + imageSize,
                            ReadBE32(data + offset + 0x0C), channels, frame);
        }
        file.frames.push_back(frame);

        offset += frameSize;
        frameSize = nextSize;
    }
}

void ParseThpData(gcesfa::formats::ThpFile& file)
{
    const uint8_t* data = file.data.data();

    file.header.magic = ReadBE32(data + kHeaderMagic);
    file.header.version = ReadBE32(data + kHeaderVersion);
    file.header.maxFrameSize = ReadBE32(data + kHeaderMaxFrameSize);
    file.header.maxAudioSamples = ReadBE32(data + kHeaderMaxAudio);
    file.header.frameRate = gcesfa::utils::ReadF32(data + kHeaderFrameRate, true);
    file.header.numFrames = ReadBE32(data + kHeaderNumFrames);
    file.header.firstFrameSize = ReadBE32(data + kHeaderFirstSize);
    file.header.allFramesSize = ReadBE32(data + kHeaderAllFramesSize);
    file.header.componentsOffset = ReadBE32(data + kHeaderComponents);
    file.header.frameOffsetsOffset = ReadBE32(data + kHeaderFrameOffsets);
    file.header.firstFrameOffset = ReadBE32(data + kHeaderFirstFrame);
    file.header.lastFrameOffset = ReadBE32(data + kHeaderLastFrame);

    ParseComponents(file);
    ParseFrames(file);
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseThp(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto thp = std::make_shared<gcesfa::formats::ThpFile>();
    thp->data.resize(meta.size);

    reader.Seek(0, esfa::stream::SeekOffsetType::Start);
    if (meta.size > 0) {
        reader.Read(reinterpret_cast<char*>(thp->data.data()), static_cast<int32_t>(meta.size));
    }

    if (thp->data.size() < kHeaderSize) {
        throw std::runtime_error("ParseThp: blob smaller than header");
    }

    if (ReadBE32(thp->data.data()) != kThpMagic) {
        throw std::runtime_error("ParseThp: bad magic, expected 'THP'");
    }

    ParseThpData(*thp);

    gcesfa::log(
        gcesfa::LogLevel::Debug,
        "[GCESFA] THP successfully parsed '%s' (%zu bytes, %zu frames)",
        meta.sourceFile.string().c_str(), meta.size, thp->frames.size());

    return thp;
}

void ExportThp(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto thp = std::static_pointer_cast<gcesfa::formats::ThpFile>(asset);
    if (thp->data.empty() && !thp->frames.empty()) {
        const bool hasAudio = thp->HasAudio();
        const uint32_t numFrames = static_cast<uint32_t>(thp->frames.size());
        const uint32_t compOffset = 0x30u;
        const uint32_t compSize = 20u + 12u + (hasAudio ? 16u : 0u);
        const uint32_t frameOffsetsOffset = compOffset + compSize;
        const uint32_t firstFrameOffset = gcesfa::utils::Align32(frameOffsetsOffset + numFrames * 4u);

        std::vector<uint32_t> frameSizes(numFrames, 0);
        uint32_t maxFrameSize = 0;
        uint32_t totalFramesSize = 0;
        for (uint32_t frameIndex = 0; frameIndex < numFrames; ++frameIndex) {
            const auto& frame = thp->frames[frameIndex];
            const uint32_t headerSize = hasAudio ? 16u : 12u;
            const uint32_t imagePadded = gcesfa::utils::Align32(static_cast<uint32_t>(frame.imageBytes.size()));
            const uint32_t audioPadded =
                hasAudio ? gcesfa::utils::Align32(static_cast<uint32_t>(frame.audioBytes.size())) : 0u;
            const uint32_t frameSize = gcesfa::utils::Align32(headerSize + imagePadded + audioPadded);
            frameSizes[frameIndex] = frameSize;
            if (frameSize > maxFrameSize) maxFrameSize = frameSize;
            totalFramesSize += frameSize;
        }

        const uint32_t lastFrameOffset = firstFrameOffset + totalFramesSize - frameSizes.back();
        gcesfa::utils::WriteBytes(writer, "THP\0", 4);
        writer.Write(thp->header.version != 0 ? thp->header.version : 0x00011000u);
        writer.Write(maxFrameSize);
        writer.Write(thp->header.maxAudioSamples);
        writer.Write(thp->header.frameRate);
        writer.Write(numFrames);
        writer.Write(frameSizes.front());
        writer.Write(totalFramesSize);
        writer.Write(compOffset);
        writer.Write(frameOffsetsOffset);
        writer.Write(firstFrameOffset);
        writer.Write(lastFrameOffset);

        writer.Write(hasAudio ? 2u : 1u);
        uint8_t compTypes[16];
        std::memset(compTypes, 0xFF, sizeof(compTypes));
        compTypes[0] = 0;
        if (hasAudio) compTypes[1] = 1;
        gcesfa::utils::WriteBytes(writer, compTypes, sizeof(compTypes));

        writer.Write(thp->video.width);
        writer.Write(thp->video.height);
        writer.Write(thp->video.videoType);

        if (hasAudio) {
            writer.Write(thp->audio.channels);
            writer.Write(thp->audio.sampleRate);
            writer.Write(thp->audio.numSamples);
            writer.Write(thp->audio.numTracks != 0 ? thp->audio.numTracks : 1u);
        }

        uint32_t relativeOffset = 0;
        for (uint32_t frameIndex = 0; frameIndex < numFrames; ++frameIndex) {
            writer.Write(relativeOffset);
            relativeOffset += frameSizes[frameIndex];
        }

        gcesfa::utils::WriteZeros(writer, firstFrameOffset - (frameOffsetsOffset + numFrames * 4u));

        for (uint32_t frameIndex = 0; frameIndex < numFrames; ++frameIndex) {
            const auto& frame = thp->frames[frameIndex];
            const uint32_t nextSize = (frameIndex + 1 < numFrames) ? frameSizes[frameIndex + 1] : frameSizes[0];
            const uint32_t prevSize = (frameIndex > 0) ? frameSizes[frameIndex - 1] : frameSizes.back();
            const uint32_t imageSize = static_cast<uint32_t>(frame.imageBytes.size());
            const uint32_t imagePadded = gcesfa::utils::Align32(imageSize);
            const uint32_t audioSize = hasAudio ? static_cast<uint32_t>(frame.audioBytes.size()) : 0u;
            const uint32_t audioPadded = hasAudio ? gcesfa::utils::Align32(audioSize) : 0u;

            writer.Write(nextSize);
            writer.Write(prevSize);
            writer.Write(imagePadded);
            if (hasAudio) writer.Write(audioPadded);

            gcesfa::utils::WriteBytes(writer, frame.imageBytes.data(), frame.imageBytes.size());
            gcesfa::utils::WriteZeros(writer, imagePadded - imageSize);

            if (hasAudio) {
                gcesfa::utils::WriteBytes(writer, frame.audioBytes.data(), frame.audioBytes.size());
                gcesfa::utils::WriteZeros(writer, audioPadded - audioSize);
            }

            const uint32_t written = (hasAudio ? 16u : 12u) + imagePadded + audioPadded;
            gcesfa::utils::WriteZeros(writer, frameSizes[frameIndex] - written);
        }
        return;
    }

    bool swapToLE = (writer.GetEndianness() != esfa::bit::Endianness::Big);

    if (swapToLE && thp->data.size() >= 0x30) {
        uint8_t* data = thp->data.data();
        size_t size = thp->data.size();

        uint32_t magic = ReadBE32(data + 0x00);
        // "THP\0" = 0x54485000
        if (magic == 0x54485000) {
            uint32_t numFrames = ReadBE32(data + 0x14);
            uint32_t firstFrameSize = ReadBE32(data + 0x18);
            uint32_t compInfoOffset = ReadBE32(data + 0x20);
            uint32_t offsetTableOffset = ReadBE32(data + 0x24);
            uint32_t movieDataOffset = ReadBE32(data + 0x28);

            // Swap ThpHeader
            // Skip magic kept as "THP0"
            SwapU32(data, 0x04);  // version
            SwapU32(data, 0x08);  // maxFrameSize
            SwapU32(data, 0x0C);  // maxAudioSamples
            SwapF32(data, 0x10);  // frameRate
            SwapU32(data, 0x14);  // numFrames
            SwapU32(data, 0x18);  // firstFrameSize
            SwapU32(data, 0x1C);  // allFramesSize
            SwapU32(data, 0x20);  // componentsOffset
            SwapU32(data, 0x24);  // frameOffsetsOffset
            SwapU32(data, 0x28);  // firstFrameOffset
            SwapU32(data, 0x2C);  // lastFrameOffset

            // Swap Component Info
            bool hasAudio = false;
            if (compInfoOffset != 0 && compInfoOffset + 20 <= size) {
                uint32_t numComponents = ReadBE32(data + compInfoOffset);
                SwapU32(data, compInfoOffset);  // numComponents

                size_t compBodyOffset = compInfoOffset + 20;
                for (uint32_t c = 0; c < numComponents && c < 16; ++c) {
                    uint8_t compType = data[compInfoOffset + 4 + c];
                    if (compType == 0) {
                        // Video Component Info (0x0C bytes)
                        if (compBodyOffset + 12 <= size) {
                            SwapU32(data, compBodyOffset + 0);  // width
                            SwapU32(data, compBodyOffset + 4);  // height
                            SwapU32(data, compBodyOffset + 8);  // videoType
                            compBodyOffset += 12;
                        }
                    } else if (compType == 1) {
                        // Audio Component Info (0x10 bytes)
                        hasAudio = true;
                        if (compBodyOffset + 16 <= size) {
                            SwapU32(data, compBodyOffset + 0);   // channels
                            SwapU32(data, compBodyOffset + 4);   // sampleRate
                            SwapU32(data, compBodyOffset + 8);   // numSamples
                            SwapU32(data, compBodyOffset + 12);  // numTracks
                            compBodyOffset += 16;
                        }
                    }
                }
            }

            // Swap Offset Table if present
            if (offsetTableOffset != 0 && offsetTableOffset + numFrames * 4 <= size) {
                for (uint32_t f = 0; f < numFrames; ++f) {
                    SwapU32(data, offsetTableOffset + f * 4);
                }
            }

            // Process each frame
            size_t frameHdrSize = hasAudio ? 16 : 12;
            size_t curFrameOffset = movieDataOffset;
            uint32_t curFrameSize = firstFrameSize;

            for (uint32_t f = 0; f < numFrames; ++f) {
                if (curFrameOffset + frameHdrSize > size) {
                    break;
                }

                uint32_t nextSize = ReadBE32(data + curFrameOffset + 0x00);
                uint32_t imageSize = ReadBE32(data + curFrameOffset + 0x08);
                uint32_t audioSize = hasAudio ? ReadBE32(data + curFrameOffset + 0x0C) : 0;

                // Swap ThpFrameHeader
                SwapU32(data, curFrameOffset + 0x00);  // nextSize
                SwapU32(data, curFrameOffset + 0x04);  // prevSize
                SwapU32(data, curFrameOffset + 0x08);  // imageSize
                if (hasAudio) {
                    SwapU32(data, curFrameOffset + 0x0C);  // audioSize
                }

                // Swap ThpAudioHeader if present
                if (hasAudio && audioSize >= 0x50) {
                    size_t audioHdrOffset = curFrameOffset + frameHdrSize + imageSize;
                    if (audioHdrOffset + 0x50 <= size) {
                        SwapU32(data, audioHdrOffset + 0x00);  // channelSize
                        SwapU32(data, audioHdrOffset + 0x04);  // numSamples
                        for (size_t i = 0; i < 16; ++i) {
                            SwapS16(data, audioHdrOffset + 0x08 + i * 2);  // lCoef
                        }
                        for (size_t i = 0; i < 16; ++i) {
                            SwapS16(data, audioHdrOffset + 0x28 + i * 2);  // rCoef
                        }
                        SwapS16(data, audioHdrOffset + 0x48);  // lPrev1
                        SwapS16(data, audioHdrOffset + 0x4A);  // lPrev2
                        SwapS16(data, audioHdrOffset + 0x4C);  // rPrev1
                        SwapS16(data, audioHdrOffset + 0x4E);  // rPrev2
                    }
                }

                curFrameOffset += curFrameSize;
                curFrameSize = nextSize;
            }
        }
    }

    writer.Write(reinterpret_cast<char*>(thp->data.data()), thp->data.size());
}

} // namespace

namespace gcesfa::formats {

std::vector<uint8_t> ThpFile::FrameJpeg(uint32_t index) const
{
    std::vector<uint8_t> out;
    if (index >= frames.size()) {
        return out;
    }

    const ThpFrame& frame = frames[index];
    if (frame.imageOffset > data.size() || data.size() - frame.imageOffset < frame.imageSize) {
        return out;
    }

    const uint8_t* src = data.data() + frame.imageOffset;
    const size_t size = frame.imageSize;

    size_t sos = size;
    for (size_t i = 0; i + 1 < size; ++i) {
        if (src[i] == 0xFF && src[i + 1] == 0xDA) {
            sos = i;
            break;
        }
    }

    out.reserve(size + 0x40);
    if (sos == size || size - sos < 4) {
        out.assign(src, src + size);
        return out;
    }

    const size_t entropy = sos + 2 + ReadBE16(src + sos + 2);
    if (entropy >= size) {
        out.assign(src, src + size);
        return out;
    }

    size_t end = size;
    for (size_t back = 2; back <= 8 && back <= size - entropy; ++back) {
        if (src[size - back] != 0xFF || src[size - back + 1] != 0xD9) {
            continue;
        }
        end = size - back;
        break;
    }
    while (end == size && end > entropy + 1 && src[end - 1] == 0 && size - end < 8) {
        --end;
    }

    out.insert(out.end(), src, src + entropy);
    for (size_t i = entropy; i < end; ++i) {
        out.push_back(src[i]);
        if (src[i] == 0xFF) {
            out.push_back(0x00);
        }
    }
    out.push_back(0xFF);
    out.push_back(0xD9);
    return out;
}

void RegisterThp(esfa::interface::Registry& registry)
{
    registry.RegisterReader("thp", ParseThp);
    registry.RegisterWriter("thp", ExportThp);
}

} // namespace gcesfa::formats
