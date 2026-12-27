/**
 * @file brfnt.cpp
 *
 * In place byte swapper for the NW4R binary font (RFNT).
 *
 * Layout:
 *  - 0x00 file header: signature u32, byte order u16, version u16, file size u32,
 *    header size u16, block count u16
 *  - blocks from the header size on, each with kind u32 and size u32 followed by its payload
 *  - FINF: font information, with three offsets to the glyph, width and code map blocks
 *  - TGLP: texture glyph, whose sheet image stays as raw texture data
 *  - CWDH: character widths, whose width table is byte data
 *  - CMAP: code map, whose map info is u16 data laid out by the mapping method
 *  - any other block is left untouched
 *
 * Offsets inside the file are measured from the start of the file and stay valid.
 */

#include "gcesfa/formats/nw4r/brfnt.hpp"

#include <algorithm>
#include <any>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/stream.hpp"
#include "gcesfa/utils/writer_utils.hpp"

namespace {

using gcesfa::utils::ReadBE32;
using gcesfa::utils::WriteBytes;

constexpr size_t kFileHeaderSize = 0x10;
constexpr size_t kBlockHeaderSize = 0x08;

constexpr uint32_t kSigRfnt = 0x52464E54;
constexpr uint32_t kKindFinf = 0x46494E46;
constexpr uint32_t kKindTglp = 0x54474C50;
constexpr uint32_t kKindCwdh = 0x43574448;
constexpr uint32_t kKindCmap = 0x434D4150;

constexpr size_t kFinfSize = 0x18;
constexpr size_t kTglpSize = 0x18;
constexpr size_t kCwdhHeaderSize = 0x08;
constexpr size_t kCmapHeaderSize = 0x0C;

uint16_t ReadBE16At(const std::vector<uint8_t>& data, size_t offset)
{
    return static_cast<uint16_t>((static_cast<uint16_t>(data[offset]) << 8) | data[offset + 1]);
}

void SwapAt(std::vector<uint8_t>& data, size_t offset, size_t width)
{
    std::reverse(data.begin() + static_cast<std::ptrdiff_t>(offset),
                 data.begin() + static_cast<std::ptrdiff_t>(offset + width));
}

void Require(const std::vector<uint8_t>& data, size_t offset, size_t length, const std::string& name, const char* what)
{
    if (offset > data.size() || length > data.size() - offset) {
        throw std::runtime_error("BRFNT '" + name + "' " + what + " leaves the file");
    }
}

void SwapFinf(std::vector<uint8_t>& data, size_t payload, size_t payloadSize, const std::string& name)
{
    if (payloadSize < kFinfSize) {
        throw std::runtime_error("BRFNT '" + name + "' FINF block is too small");
    }
    SwapAt(data, payload + 0x02, 2);
    SwapAt(data, payload + 0x08, 4);
    SwapAt(data, payload + 0x0C, 4);
    SwapAt(data, payload + 0x10, 4);
}

void SwapTglp(std::vector<uint8_t>& data, size_t payload, size_t payloadSize, const std::string& name)
{
    if (payloadSize < kTglpSize) {
        throw std::runtime_error("BRFNT '" + name + "' TGLP block is too small");
    }
    SwapAt(data, payload + 0x04, 4);
    for (size_t offset = 0x08; offset <= 0x12; offset += 2) {
        SwapAt(data, payload + offset, 2);
    }
    SwapAt(data, payload + 0x14, 4);
}

void SwapCwdh(std::vector<uint8_t>& data, size_t payload, size_t payloadSize, const std::string& name)
{
    if (payloadSize < kCwdhHeaderSize) {
        throw std::runtime_error("BRFNT '" + name + "' CWDH block is too small");
    }
    SwapAt(data, payload + 0x00, 2);
    SwapAt(data, payload + 0x02, 2);
    SwapAt(data, payload + 0x04, 4);
}

void SwapCmap(std::vector<uint8_t>& data, size_t payload, size_t payloadSize, const std::string& name)
{
    if (payloadSize < kCmapHeaderSize) {
        throw std::runtime_error("BRFNT '" + name + "' CMAP block is too small");
    }

    const uint16_t begin = ReadBE16At(data, payload + 0x00);
    const uint16_t end = ReadBE16At(data, payload + 0x02);
    const uint16_t method = ReadBE16At(data, payload + 0x04);

    size_t mapWords = 0;
    switch (method) {
    case 0:
        mapWords = 1;
        break;
    case 1:
        mapWords = static_cast<size_t>(end) - begin + 1;
        break;
    case 2:
        Require(data, payload + kCmapHeaderSize, 2, name, "CMAP scan table");
        mapWords = 1 + static_cast<size_t>(ReadBE16At(data, payload + kCmapHeaderSize)) * 2;
        break;
    default:
        throw std::runtime_error("BRFNT '" + name + "' CMAP has unknown mapping method " + std::to_string(method));
    }

    if (kCmapHeaderSize + mapWords * 2 > payloadSize) {
        throw std::runtime_error("BRFNT '" + name + "' CMAP map info leaves its block");
    }

    for (size_t offset = 0; offset <= 0x06; offset += 2) {
        SwapAt(data, payload + offset, 2);
    }
    SwapAt(data, payload + 0x08, 4);
    for (size_t i = 0; i < mapWords; ++i) {
        SwapAt(data, payload + kCmapHeaderSize + i * 2, 2);
    }
}

void SwapBrfnt(std::vector<uint8_t>& data, const std::string& name)
{
    Require(data, 0, kFileHeaderSize, name, "file header");

    if (ReadBE32(data.data()) != kSigRfnt) {
        throw std::runtime_error("BRFNT '" + name + "' has an unexpected signature");
    }

    const uint16_t headerSize = ReadBE16At(data, 0x0C);
    const uint16_t blockCount = ReadBE16At(data, 0x0E);

    size_t blockOffset = headerSize;
    for (uint16_t i = 0; i < blockCount; ++i) {
        Require(data, blockOffset, kBlockHeaderSize, name, "block header");

        const uint32_t kind = ReadBE32(data.data() + blockOffset);
        const uint32_t size = ReadBE32(data.data() + blockOffset + 4);
        if (size < kBlockHeaderSize) {
            throw std::runtime_error("BRFNT '" + name + "' has a block smaller than its header");
        }
        Require(data, blockOffset, size, name, "block");

        const size_t payload = blockOffset + kBlockHeaderSize;
        const size_t payloadSize = size - kBlockHeaderSize;

        switch (kind) {
        case kKindFinf:
            SwapFinf(data, payload, payloadSize, name);
            break;
        case kKindTglp:
            SwapTglp(data, payload, payloadSize, name);
            break;
        case kKindCwdh:
            SwapCwdh(data, payload, payloadSize, name);
            break;
        case kKindCmap:
            SwapCmap(data, payload, payloadSize, name);
            break;
        default:
            break;
        }

        SwapAt(data, blockOffset + 0, 4);
        SwapAt(data, blockOffset + 4, 4);
        blockOffset += size;
    }

    SwapAt(data, 0x00, 4);
    SwapAt(data, 0x04, 2);
    SwapAt(data, 0x06, 2);
    SwapAt(data, 0x08, 4);
    SwapAt(data, 0x0C, 2);
    SwapAt(data, 0x0E, 2);
}

std::string ResourceName(const esfa::interface::AssetMeta& meta)
{
    std::string name = meta.sourceFile.filename().string();
    if (name.empty()) {
        name = meta.name;
    }
    return name;
}

void PopulateBrfntFields(gcesfa::formats::BrfntFile& brfnt, const std::vector<uint8_t>& raw)
{
    if (raw.size() < 0x30) return;
    const uint8_t* bytes = raw.data();
    if (bytes[0] != 'R' || bytes[1] != 'F' || bytes[2] != 'N' || bytes[3] != 'T') return;

    brfnt.header.signature = ReadBE32(bytes + 0x00);
    brfnt.header.byteOrder = gcesfa::utils::ReadBE16(bytes + 0x04);
    brfnt.header.version = gcesfa::utils::ReadBE16(bytes + 0x06);
    brfnt.header.fileSize = ReadBE32(bytes + 0x08);
    brfnt.header.finfOffset = gcesfa::utils::ReadBE16(bytes + 0x0C);
    brfnt.header.sectionNum = gcesfa::utils::ReadBE16(bytes + 0x0E);

    const size_t finfOffset = brfnt.header.finfOffset;
    if (finfOffset + 0x20 > raw.size()) return;
    brfnt.finf.magic = ReadBE32(bytes + finfOffset + 0x00);
    brfnt.finf.size = ReadBE32(bytes + finfOffset + 0x04);
    brfnt.finf.fontType = bytes[finfOffset + 0x08];
    brfnt.finf.leading = bytes[finfOffset + 0x09];
    brfnt.finf.defaultGlyphIndex = gcesfa::utils::ReadBE16(bytes + finfOffset + 0x0A);
    brfnt.finf.defaultLeftSpacing = bytes[finfOffset + 0x0C];
    brfnt.finf.defaultGlyphWidth = bytes[finfOffset + 0x0D];
    brfnt.finf.defaultCharWidth = bytes[finfOffset + 0x0E];
    brfnt.finf.encoding = bytes[finfOffset + 0x0F];
    brfnt.finf.tglpOffset = ReadBE32(bytes + finfOffset + 0x10);
    brfnt.finf.cwdhOffset = ReadBE32(bytes + finfOffset + 0x14);
    brfnt.finf.cmapOffset = ReadBE32(bytes + finfOffset + 0x18);

    const size_t tglpOffset = brfnt.finf.tglpOffset;
    if (tglpOffset < 8 || tglpOffset + 0x18 > raw.size()) return;
    brfnt.tglp.magic = ReadBE32(bytes + tglpOffset - 8);
    brfnt.tglp.size = ReadBE32(bytes + tglpOffset - 4);
    brfnt.tglp.cellWidth = bytes[tglpOffset + 0x00];
    brfnt.tglp.cellHeight = bytes[tglpOffset + 0x01];
    brfnt.tglp.cellBaseline = bytes[tglpOffset + 0x02];
    brfnt.tglp.maxCharWidth = bytes[tglpOffset + 0x03];
    brfnt.tglp.sheetSize = ReadBE32(bytes + tglpOffset + 0x04);
    brfnt.tglp.sheetNum = gcesfa::utils::ReadBE16(bytes + tglpOffset + 0x08);
    brfnt.tglp.sheetFormat = gcesfa::utils::ReadBE16(bytes + tglpOffset + 0x0A);
    brfnt.tglp.sheetColumn = gcesfa::utils::ReadBE16(bytes + tglpOffset + 0x0C);
    brfnt.tglp.sheetRow = gcesfa::utils::ReadBE16(bytes + tglpOffset + 0x0E);
    brfnt.tglp.sheetWidth = gcesfa::utils::ReadBE16(bytes + tglpOffset + 0x10);
    brfnt.tglp.sheetHeight = gcesfa::utils::ReadBE16(bytes + tglpOffset + 0x12);
    brfnt.tglp.sheetDataOffset = ReadBE32(bytes + tglpOffset + 0x14);
    brfnt.hasTglp = true;

    if (brfnt.tglp.sheetSize == 0 || brfnt.tglp.sheetNum == 0 || brfnt.tglp.sheetDataOffset >= raw.size()) {
        return;
    }
    for (uint16_t sheetIndex = 0; sheetIndex < brfnt.tglp.sheetNum; ++sheetIndex) {
        const size_t sheetOffset =
            static_cast<size_t>(brfnt.tglp.sheetDataOffset) + static_cast<size_t>(sheetIndex) * brfnt.tglp.sheetSize;
        if (sheetOffset >= raw.size()) break;
        const size_t sheetLength = std::min<size_t>(brfnt.tglp.sheetSize, raw.size() - sheetOffset);
        brfnt.sheets.emplace_back(raw.begin() + static_cast<std::ptrdiff_t>(sheetOffset),
                                  raw.begin() + static_cast<std::ptrdiff_t>(sheetOffset + sheetLength));
    }
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseBrfnt(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto brfnt = std::make_shared<gcesfa::formats::BrfntFile>();

    brfnt->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(brfnt->data.data()), static_cast<int32_t>(meta.size));
    }

    PopulateBrfntFields(*brfnt, brfnt->data);

    if (reader.GetEndianness() == esfa::bit::Endianness::Native) {
        return brfnt;
    }

    SwapBrfnt(brfnt->data, ResourceName(meta));
    return brfnt;
}

void ExportBrfnt(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto brfnt = std::static_pointer_cast<gcesfa::formats::BrfntFile>(asset);
    WriteBytes(writer, brfnt->data.data(), brfnt->data.size());
}

} // namespace

namespace gcesfa::formats {

void RegisterBrfnt(esfa::interface::Registry& registry)
{
    registry.RegisterReader("brfnt", ParseBrfnt);
    registry.RegisterWriter("brfnt", ExportBrfnt);
}

} // namespace gcesfa::formats
