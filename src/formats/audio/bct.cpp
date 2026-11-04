/**
 * @file bct.cpp
 *
 * In-place byte swapper and parser for the BCT (Binary Controller Sound Table) format.
 */

#include "gcesfa/formats/audio/bct.hpp"
#include "gcesfa/utils/endian_utils.hpp"

#include <any>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/stream.hpp"

namespace {

using gcesfa::utils::ReadU16;
using gcesfa::utils::ReadU32;
using gcesfa::utils::Swap16;
using gcesfa::utils::Swap32;

std::string ReadCString(const uint8_t* data, size_t size, size_t offset) {
    if (offset >= size) return {};
    const char* text = reinterpret_cast<const char*>(data + offset);
    size_t length = 0;
    while (offset + length < size && text[length] != '\0' && length < 0x100) length++;
    return std::string(text, length);
}

bool ParseTable(const uint8_t* raw, size_t size, bool little, gcesfa::formats::BctFile& out) {
    const uint32_t soundCount = ReadU32(raw + 0x00, !little);
    const uint32_t paramOff   = ReadU32(raw + 0x04, !little);
    const uint32_t nameOff    = ReadU32(raw + 0x08, !little);

    if (soundCount == 0 || soundCount > 0x10000 || paramOff >= size || nameOff >= size) {
        return false;
    }

    out.parameterTableOffset = paramOff;
    out.nameTableOffset = nameOff;
    out.entries.clear();
    out.entries.reserve(soundCount);

    constexpr size_t kParamSize = sizeof(gcesfa::formats::BctParameter);

    for (uint32_t i = 0; i < soundCount; ++i) {
        const size_t pEntry = paramOff + static_cast<size_t>(i) * kParamSize;
        if (pEntry + kParamSize > size) break;

        gcesfa::formats::BctEntry entry;
        entry.soundIndex = ReadU16(raw + pEntry + 0x00, !little);
        entry.unknown04  = ReadU16(raw + pEntry + 0x04, !little);

        const size_t nEntry = nameOff + static_cast<size_t>(i) * 4;
        if (nEntry + 4 <= size) {
            const uint32_t strOff = ReadU32(raw + nEntry, !little);
            entry.name = ReadCString(raw, size, strOff);
            if (entry.name.empty() && strOff < size) {
                entry.name = ReadCString(raw, size, nameOff + strOff);
            }
        }
        out.entries.push_back(std::move(entry));
    }

    return !out.entries.empty();
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseBct(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto file = std::make_shared<gcesfa::formats::BctFile>();
    file->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(file->data.data()),
                    static_cast<int32_t>(meta.size));
    }

    if (file->data.size() < sizeof(gcesfa::formats::BctHeader)) {
        return file;
    }

    const uint8_t* raw = file->data.data();
    const size_t size = file->data.size();

    if (!ParseTable(raw, size, false, *file)) {
        ParseTable(raw, size, true, *file);
    }

    return file;
}

void ExportBct(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto file = std::static_pointer_cast<gcesfa::formats::BctFile>(asset);
    if (!file->data.empty()) {
        writer.Write(reinterpret_cast<char*>(file->data.data()), file->data.size());
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterBct(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bct", ParseBct);
    registry.RegisterWriter("bct", ExportBct);
}

void SwapBctInPlace(uint8_t* data, size_t size)
{
    if (data == nullptr || size < sizeof(BctHeader)) {
        return;
    }

    BctHeader header;
    std::memcpy(&header, data, sizeof(header));

    const uint32_t soundCount = Swap32(header.soundCount);
    const uint32_t parameterTableOffset = Swap32(header.parameterTableOffset);
    const uint32_t nameTableOffset = Swap32(header.nameTableOffset);
    header.soundCount = soundCount;
    header.parameterTableOffset = parameterTableOffset;
    header.nameTableOffset = nameTableOffset;
    std::memcpy(data, &header, sizeof(header));

    // Parameter table
    for (uint32_t i = 0; i < soundCount; ++i) {
        const size_t entry = parameterTableOffset + static_cast<size_t>(i) * sizeof(BctParameter);
        if (entry + sizeof(BctParameter) > size) {
            break;
        }

        BctParameter parameter;
        std::memcpy(&parameter, data + entry, sizeof(parameter));
        parameter.soundIndex = Swap16(parameter.soundIndex);
        parameter.unknown04 = Swap16(parameter.unknown04);
        std::memcpy(data + entry, &parameter, sizeof(parameter));
    }

    // Name table, one u32 name offset per sound.
    for (uint32_t i = 0; i < soundCount; ++i) {
        const size_t entry = nameTableOffset + static_cast<size_t>(i) * 4;
        if (entry + 4 > size) {
            break;
        }

        uint32_t nameOffset;
        std::memcpy(&nameOffset, data + entry, 4);
        nameOffset = Swap32(nameOffset);
        std::memcpy(data + entry, &nameOffset, 4);
    }
}

} // namespace gcesfa::formats
