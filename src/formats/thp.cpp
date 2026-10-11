/**
 * @file thp.cpp
 *
 * Parser and exporter for Tecmo Home Production (.thp) video format.
 *
 * References:
 *  - https://www.lumasworkshop.com/wiki/THP_(File_Format)
 */

#include "gcesfa/formats/thp.hpp"
#include "gcesfa/utils/writer_utils.hpp"
#include "gcesfa/logger.hpp"

#include <cstdint>
#include <cstring>
#include <memory>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"

namespace {

using gcesfa::utils::ReadBE32;
using gcesfa::utils::ReadBE16;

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

std::shared_ptr<esfa::interface::ParsedAsset> ParseThp(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto thp = std::make_shared<gcesfa::formats::ThpFile>();
    thp->data.resize(meta.size);

    reader.Seek(0, esfa::stream::SeekOffsetType::Start);
    reader.Read(reinterpret_cast<char*>(thp->data.data()), static_cast<int32_t>(meta.size));

    gcesfa::log(
        gcesfa::LogLevel::Debug,
        "[GCESFA] THP successfully parsed '%s' (%zu bytes)",
        meta.sourceFile.string().c_str(), meta.size);

    return thp;
}

void ExportThp(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto thp = std::static_pointer_cast<gcesfa::formats::ThpFile>(asset);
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

void RegisterThp(esfa::interface::Registry& registry)
{
    registry.RegisterReader("thp", ParseThp);
    registry.RegisterWriter("thp", ExportThp);
}

} // namespace gcesfa::formats
