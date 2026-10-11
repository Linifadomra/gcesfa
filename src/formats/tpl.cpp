/**
 * @file tpl.cpp
 *
 * Parser and exporter for Nintendo TPL (Texture Palette) format.
 */

#include "gcesfa/formats/tpl.hpp"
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

static void SwapU16(uint8_t* data, size_t offset) {
    uint16_t value = ReadBE16(data + offset);
    std::memcpy(data + offset, &value, sizeof(value));
}

static void SwapF32(uint8_t* data, size_t offset) {
    uint32_t temp = ReadBE32(data + offset);
    std::memcpy(data + offset, &temp, sizeof(temp));
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseTpl(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    // Just read the entire file as-is
    auto tpl = std::make_shared<gcesfa::formats::TplFile>();
    tpl->data.resize(meta.size);

    reader.Seek(0, esfa::stream::SeekOffsetType::Start);
    reader.Read(reinterpret_cast<char*>(tpl->data.data()), static_cast<int32_t>(meta.size));

    gcesfa::log(
        gcesfa::LogLevel::Debug,
        "[GCESFA] TPL successfully parsed '%s' (%zu bytes)",
        meta.sourceFile.string().c_str(), meta.size);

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
