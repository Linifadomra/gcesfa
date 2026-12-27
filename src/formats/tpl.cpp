/**
 * @file tpl.cpp
 *
 * Parser and exporter for Nintendo TPL (Texture Palette) format.
 */

#include "gcesfa/formats/tpl.hpp"
#include "gcesfa/utils/writer_utils.hpp"
#include "gcesfa/logger.hpp"

#include <bit>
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

static void SwapU16(uint8_t* data, size_t offset) {
    uint16_t value = ReadBE16(data + offset);
    std::memcpy(data + offset, &value, sizeof(value));
}

static void SwapF32(uint8_t* data, size_t offset) {
    uint32_t temp = ReadBE32(data + offset);
    std::memcpy(data + offset, &temp, sizeof(temp));
}

static size_t ComputeTplImageDataSize(uint16_t width, uint16_t height, uint32_t format) {
    uint32_t bw = 4, bh = 4, bsize = 32;
    switch (format) {
        case 0: bw = 8; bh = 8; bsize = 32; break; // I4
        case 1: bw = 8; bh = 4; bsize = 32; break; // I8
        case 2: bw = 8; bh = 4; bsize = 32; break; // IA4
        case 3: bw = 4; bh = 4; bsize = 32; break; // IA8
        case 4: bw = 4; bh = 4; bsize = 32; break; // RGB565
        case 5: bw = 4; bh = 4; bsize = 32; break; // RGB5A3
        case 6: bw = 4; bh = 4; bsize = 64; break; // RGBA8
        case 8: bw = 8; bh = 8; bsize = 32; break; // C4
        case 9: bw = 8; bh = 4; bsize = 32; break; // C8
        case 10: bw = 4; bh = 4; bsize = 32; break; // C14X2
        case 14: bw = 8; bh = 8; bsize = 32; break; // CMPR
        default: bw = 4; bh = 4; bsize = 32; break;
    }
    uint32_t blocksWide = (width + bw - 1) / bw;
    uint32_t blocksHigh = (height + bh - 1) / bh;
    return static_cast<size_t>(blocksWide) * blocksHigh * bsize;
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseTpl(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto tpl = std::make_shared<gcesfa::formats::TplFile>();
    tpl->data.resize(meta.size);

    reader.Seek(0, esfa::stream::SeekOffsetType::Start);
    reader.Read(reinterpret_cast<char*>(tpl->data.data()), static_cast<int32_t>(meta.size));

    if (tpl->data.size() >= 12) {
        const uint8_t* raw = tpl->data.data();
        const size_t sz = tpl->data.size();

        tpl->header.identifier = ReadBE32(raw + 0);
        tpl->header.imageCount = ReadBE32(raw + 4);
        tpl->header.imageTableOffset = ReadBE32(raw + 8);

        size_t descOffset = tpl->header.imageTableOffset;
        for (uint32_t i = 0; i < tpl->header.imageCount; ++i) {
            if (descOffset + 8 > sz) break;

            uint32_t imgHdrOff = ReadBE32(raw + descOffset + 0);
            uint32_t palHdrOff = ReadBE32(raw + descOffset + 4);
            descOffset += 8;

            gcesfa::formats::TplImageEntry entry;
            if (imgHdrOff != 0 && imgHdrOff + 0x24 <= sz) {
                const uint8_t* ih = raw + imgHdrOff;
                entry.header.height = ReadBE16(ih + 0);
                entry.header.width = ReadBE16(ih + 2);
                entry.header.format = ReadBE32(ih + 4);
                entry.header.dataOffset = ReadBE32(ih + 8);
                entry.header.wrapS = ReadBE32(ih + 12);
                entry.header.wrapT = ReadBE32(ih + 16);
                entry.header.minFilter = ReadBE32(ih + 20);
                entry.header.magFilter = ReadBE32(ih + 24);
                entry.header.lodBias = std::bit_cast<float>(ReadBE32(ih + 28));
                entry.header.edgeLodEnable = ih[0x20];
                entry.header.minLod = ih[0x21];
                entry.header.maxLod = ih[0x22];
                entry.header.unpacked = ih[0x23];

                if (entry.header.dataOffset < sz) {
                    size_t dataLen = ComputeTplImageDataSize(entry.header.width, entry.header.height, entry.header.format);
                    size_t avail = sz - entry.header.dataOffset;
                    if (dataLen > avail) dataLen = avail;
                    entry.imageData.assign(raw + entry.header.dataOffset, raw + entry.header.dataOffset + dataLen);
                }
            }

            if (palHdrOff != 0 && palHdrOff + 0x0C <= sz) {
                const uint8_t* ph = raw + palHdrOff;
                entry.hasPalette = true;
                entry.paletteHeader.entryCount = ReadBE16(ph + 0);
                entry.paletteHeader.unpacked = ph[2];
                entry.paletteHeader.padding = ph[3];
                entry.paletteHeader.format = ReadBE32(ph + 4);
                entry.paletteHeader.dataOffset = ReadBE32(ph + 8);

                if (entry.paletteHeader.dataOffset < sz) {
                    size_t palLen = static_cast<size_t>(entry.paletteHeader.entryCount) * 2;
                    size_t avail = sz - entry.paletteHeader.dataOffset;
                    if (palLen > avail) palLen = avail;
                    entry.paletteData.assign(raw + entry.paletteHeader.dataOffset, raw + entry.paletteHeader.dataOffset + palLen);
                }
            }

            tpl->images.push_back(std::move(entry));
        }
    }

    gcesfa::log(
        gcesfa::LogLevel::Debug,
        "[GCESFA] TPL successfully parsed '%s' (%zu bytes, %zu images)",
        meta.sourceFile.string().c_str(), meta.size, tpl->images.size());

    return tpl;
}

void ExportTpl(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto tpl = std::static_pointer_cast<gcesfa::formats::TplFile>(asset);
    bool swapToLE = (writer.GetEndianness() != esfa::bit::Endianness::Big);

    if (swapToLE && tpl->data.size() >= 12) {
        uint8_t* data = tpl->data.data();
        size_t size = tpl->data.size();

        // Read header fields before swapping
        uint32_t numDescriptors = ReadBE32(data + 4);
        uint32_t descriptorArrayOffset = ReadBE32(data + 8);

        // Swap TPLPalette header
        SwapU32(data, 0);  // versionNumber
        SwapU32(data, 4);  // numDescriptors
        SwapU32(data, 8);  // descriptorArray offset

        // Process each descriptor
        size_t descOffset = descriptorArrayOffset;
        for (uint32_t i = 0; i < numDescriptors; ++i) {
            if (descOffset + 8 > size) break;

            uint32_t textureHeaderOffset = ReadBE32(data + descOffset + 0);
            uint32_t clutHeaderOffset = ReadBE32(data + descOffset + 4);

            // Swap TPLDescriptor
            SwapU32(data, descOffset + 0);  // textureHeader offset
            SwapU32(data, descOffset + 4);  // CLUTHeader offset

            // Swap TPLHeader if present
            if (textureHeaderOffset != 0 && textureHeaderOffset + 36 <= size) {
                SwapU16(data, textureHeaderOffset + 0);   // height
                SwapU16(data, textureHeaderOffset + 2);   // width
                SwapU32(data, textureHeaderOffset + 4);   // format
                SwapU32(data, textureHeaderOffset + 8);   // data offset
                SwapU32(data, textureHeaderOffset + 12);  // wrapS
                SwapU32(data, textureHeaderOffset + 16);  // wrapT
                SwapU32(data, textureHeaderOffset + 20);  // minFilter
                SwapU32(data, textureHeaderOffset + 24);  // magFilter
                SwapF32(data, textureHeaderOffset + 28);  // LODBias
                // Skip: edgeLODEnable (u8), minLOD (u8), maxLOD (u8), unpacked (u8)
            }

            // Swap TPLClutHeader if present
            if (clutHeaderOffset != 0 && clutHeaderOffset + 12 <= size) {
                SwapU16(data, clutHeaderOffset + 0);  // numEntries
                // Skip: unpacked (u8), pad8 (u8)
                SwapU32(data, clutHeaderOffset + 4);  // format
                SwapU32(data, clutHeaderOffset + 8);  // data offset
            }

            descOffset += 8;  // sizeof(TPLDescriptor)
        }
    }

    writer.Write(reinterpret_cast<char*>(tpl->data.data()), tpl->data.size());

    gcesfa::log(
        gcesfa::LogLevel::Debug,
        "[GCESFA] TPL successfully exported (%zu bytes)",
        tpl->data.size());
}

} // namespace

namespace gcesfa::formats {

void RegisterTpl(esfa::interface::Registry& registry)
{
    registry.RegisterReader("tpl", ParseTpl);
    registry.RegisterWriter("tpl", ExportTpl);
}

} // namespace gcesfa::formats
