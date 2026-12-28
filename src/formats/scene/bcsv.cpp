/**
 * @file bcsv.cpp
 *
 * In place byte swapper for the Super Mario Galaxy BCSV table (JMapInfo).
 *
 * Layout:
 *  - 0x00 header: entry count, field count, entry data offset, entry size (4 x u32)
 *  - 0x10 field table: hash u32, mask u32, data offset u16, shift u8, type u8 (0x0C each)
 *  - entry data at the entry data offset, one entry per entry size
 *  - string table right after the entry data, which is byte data and never swapped
 *
 * Several fields may share one data offset and differ only by mask and shift, so every
 * distinct offset is swapped once.
 */

#include "gcesfa/formats/scene/bcsv.hpp"

#include <algorithm>
#include <any>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/stream.hpp"
#include "gcesfa/utils/writer_utils.hpp"

namespace {

using gcesfa::utils::Align32;
using gcesfa::utils::ReadBE32;
using gcesfa::utils::WriteBytes;

constexpr size_t kHeaderSize = 0x10;
constexpr size_t kItemSize = 0x0C;

constexpr uint8_t kTypeLong = 0;
constexpr uint8_t kTypeString32 = 1;
constexpr uint8_t kTypeFloat = 2;
constexpr uint8_t kTypeLong2 = 3;
constexpr uint8_t kTypeShort = 4;
constexpr uint8_t kTypeChar = 5;
constexpr uint8_t kTypeStringPtr = 6;

uint16_t ReadBE16At(const std::vector<uint8_t>& data, size_t offset)
{
    return static_cast<uint16_t>((static_cast<uint16_t>(data[offset]) << 8) | data[offset + 1]);
}

void SwapAt(std::vector<uint8_t>& data, size_t offset, size_t width)
{
    std::reverse(data.begin() + static_cast<std::ptrdiff_t>(offset),
                 data.begin() + static_cast<std::ptrdiff_t>(offset + width));
}

size_t TypeWidth(uint8_t type)
{
    switch (type) {
    case kTypeLong:
    case kTypeFloat:
    case kTypeLong2:
    case kTypeStringPtr:
        return 4;
    case kTypeShort:
        return 2;
    default:
        return 0;
    }
}

void SwapBcsv(std::vector<uint8_t>& data, const std::string& name)
{
    if (data.size() < kHeaderSize) {
        throw std::runtime_error("BCSV '" + name + "' is smaller than its header");
    }

    const uint32_t entryCount = ReadBE32(data.data() + 0x00);
    const uint32_t fieldCount = ReadBE32(data.data() + 0x04);
    const uint32_t dataOffset = ReadBE32(data.data() + 0x08);
    const uint32_t entrySize = ReadBE32(data.data() + 0x0C);

    const uint64_t itemsEnd = kHeaderSize + static_cast<uint64_t>(fieldCount) * kItemSize;
    if (itemsEnd > data.size()) {
        throw std::runtime_error("BCSV '" + name + "' field table leaves the file");
    }

    const uint64_t entriesEnd = static_cast<uint64_t>(dataOffset) + static_cast<uint64_t>(entryCount) * entrySize;
    if (dataOffset > data.size() || entriesEnd > data.size()) {
        throw std::runtime_error("BCSV '" + name + "' entry data leaves the file");
    }

    std::vector<std::pair<uint16_t, uint8_t>> slots;
    for (uint32_t i = 0; i < fieldCount; ++i) {
        const size_t item = kHeaderSize + static_cast<size_t>(i) * kItemSize;
        const uint16_t offset = ReadBE16At(data, item + 0x08);
        const uint8_t type = data[item + 0x0B];
        const size_t width = TypeWidth(type);
        if (width == 0) {
            continue;
        }
        if (static_cast<size_t>(offset) + width > entrySize) {
            throw std::runtime_error("BCSV '" + name + "' field " + std::to_string(i) + " leaves its entry");
        }
        slots.emplace_back(offset, static_cast<uint8_t>(width));
    }
    std::sort(slots.begin(), slots.end());
    slots.erase(std::unique(slots.begin(), slots.end()), slots.end());

    for (uint32_t entry = 0; entry < entryCount; ++entry) {
        const size_t base = static_cast<size_t>(dataOffset) + static_cast<size_t>(entry) * entrySize;
        for (const auto& slot : slots) {
            SwapAt(data, base + slot.first, slot.second);
        }
    }

    for (uint32_t i = 0; i < fieldCount; ++i) {
        const size_t item = kHeaderSize + static_cast<size_t>(i) * kItemSize;
        SwapAt(data, item + 0x00, 4);
        SwapAt(data, item + 0x04, 4);
        SwapAt(data, item + 0x08, 2);
    }

    for (size_t offset = 0; offset < kHeaderSize; offset += 4) {
        SwapAt(data, offset, 4);
    }
}

std::string ResourceName(const esfa::interface::AssetMeta& meta)
{
    std::string name = meta.sourceFile.filename().string();
    if (name.empty()) {
        name = meta.name;
    }
    return name;
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseBcsv(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto bcsv = std::make_shared<gcesfa::formats::BcsvFile>();

    bcsv->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(bcsv->data.data()), static_cast<int32_t>(meta.size));
    }

    if (reader.GetEndianness() == esfa::bit::Endianness::Native) {
        return bcsv;
    }

    SwapBcsv(bcsv->data, ResourceName(meta));
    return bcsv;
}

void ExportBcsv(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto bcsv = std::static_pointer_cast<gcesfa::formats::BcsvFile>(asset);
    WriteBytes(writer, bcsv->data.data(), bcsv->data.size());
}

} // namespace

namespace gcesfa::formats {

bool LooksLikeBcsv(const uint8_t* data, size_t size)
{
    constexpr size_t kMaxFields = 0x400;
    constexpr size_t kMaxEntrySize = 0x10000;
    constexpr uint8_t kMaxType = 6;

    if (data == nullptr || size < kHeaderSize) {
        return false;
    }

    const uint32_t entryCount = ReadBE32(data + 0x00);
    const uint32_t fieldCount = ReadBE32(data + 0x04);
    const uint32_t dataOffset = ReadBE32(data + 0x08);
    const uint32_t entrySize = ReadBE32(data + 0x0C);

    if (fieldCount == 0 || fieldCount > kMaxFields) {
        return false;
    }
    if (dataOffset != kHeaderSize + static_cast<uint64_t>(fieldCount) * kItemSize) {
        return false;
    }
    if (entrySize == 0 || entrySize > kMaxEntrySize || entrySize % 4 != 0) {
        return false;
    }
    const uint64_t entriesEnd =
        static_cast<uint64_t>(dataOffset) + static_cast<uint64_t>(entryCount) * entrySize;
    if (dataOffset > size || entriesEnd > size) {
        return false;
    }

    std::vector<uint16_t> stringPtrOffsets;

    for (uint32_t i = 0; i < fieldCount; ++i) {
        const uint8_t* item = data + kHeaderSize + static_cast<size_t>(i) * kItemSize;
        const uint32_t hash = ReadBE32(item + 0x00);
        const uint32_t mask = ReadBE32(item + 0x04);
        const uint16_t offset = static_cast<uint16_t>((static_cast<uint16_t>(item[0x08]) << 8) | item[0x09]);
        const uint8_t shift = item[0x0A];
        const uint8_t type = item[0x0B];
        if (type > kMaxType) {
            return false;
        }
        if (hash == 0 && mask == 0 && offset == 0 && shift == 0 && type == 0) {
            return false;
        }

        size_t width = 1;
        size_t align = 1;
        if (type == kTypeShort) {
            width = 2;
            align = 2;
            if (shift >= 16) {
                return false;
            }
        } else if (type == kTypeChar) {
            if (shift >= 8) {
                return false;
            }
        } else if (type == kTypeString32) {
            width = 32;
            if (shift != 0) {
                return false;
            }
        } else if (TypeWidth(type) != 0) {
            width = TypeWidth(type);
            align = 4;
            if (type == kTypeFloat || type == kTypeStringPtr) {
                if (shift != 0) {
                    return false;
                }
            } else if (shift >= 32) {
                return false;
            }
        }

        if (offset % align != 0 || static_cast<size_t>(offset) + width > entrySize) {
            return false;
        }

        if (type == kTypeStringPtr) {
            stringPtrOffsets.push_back(offset);
        }
    }

    const size_t trailingStart = static_cast<size_t>(entriesEnd);
    const size_t trailingSize = size - trailingStart;

    if (stringPtrOffsets.empty()) {
        const size_t alignedEnd = Align32(trailingStart);
        if (size > alignedEnd) {
            return false;
        }
        for (size_t i = trailingStart; i < size; ++i) {
            if (data[i] != 0x00 && data[i] != 0x40) {
                return false;
            }
        }
    } else if (entryCount > 0) {
        if (trailingSize == 0) {
            return false;
        }
        const uint8_t* strTable = data + trailingStart;
        for (uint32_t entry = 0; entry < entryCount; ++entry) {
            const size_t base = static_cast<size_t>(dataOffset) + static_cast<size_t>(entry) * entrySize;
            for (uint16_t strFieldOfs : stringPtrOffsets) {
                const uint32_t strOfs = ReadBE32(data + base + strFieldOfs);
                if (strOfs >= trailingSize) {
                    return false;
                }
                if (std::memchr(strTable + strOfs, '\0', trailingSize - strOfs) == nullptr) {
                    return false;
                }
            }
        }
    }

    return true;
}

void RegisterBcsv(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bcsv", ParseBcsv);
    registry.RegisterWriter("bcsv", ExportBcsv);
    registry.RegisterReader("tbl", ParseBcsv);
    registry.RegisterWriter("tbl", ExportBcsv);
    registry.RegisterReader("banmt", ParseBcsv);
    registry.RegisterWriter("banmt", ExportBcsv);
}

} // namespace gcesfa::formats
