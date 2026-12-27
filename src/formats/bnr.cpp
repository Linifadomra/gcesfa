#include "gcesfa/formats/bnr.hpp"

#include <algorithm>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "gcesfa/utils/writer_utils.hpp"

namespace {

using gcesfa::formats::BnrFile;
using gcesfa::formats::BnrMeta;
using gcesfa::formats::kBnrImageBytes;
using gcesfa::utils::WriteBytes;
using gcesfa::utils::WriteFourCC;

constexpr uint32_t kMagicBnr1 = 0x424E5231u;
constexpr uint32_t kMagicBnr2 = 0x424E5232u;
constexpr size_t kMetaBlockSize = 0x140;

std::string ReadFixedString(const uint8_t* ptr, size_t maxLen) {
    size_t len = 0;
    while (len < maxLen && ptr[len] != 0) ++len;
    return std::string(reinterpret_cast<const char*>(ptr), len);
}

void WriteFixedString(esfa::binary::Writer& writer, const std::string& text, size_t fieldSize) {
    const size_t copyLen = std::min(text.size(), fieldSize > 0 ? fieldSize - 1 : 0);
    if (copyLen > 0) WriteBytes(writer, text.data(), copyLen);
    gcesfa::utils::WriteZeros(writer, fieldSize - copyLen);
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseBnr(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any&) {
    if (meta.size < 0x20 + kBnrImageBytes) {
        throw std::runtime_error("ParseBnr: File too small");
    }

    reader.SetEndianness(esfa::bit::Endianness::Big);
    auto bnr = std::make_shared<BnrFile>();
    bnr->magic = reader.ReadUInt32();
    if (bnr->magic != kMagicBnr1 && bnr->magic != kMagicBnr2) {
        throw std::runtime_error("ParseBnr: Invalid BNR signature");
    }

    reader.Read(reinterpret_cast<char*>(bnr->padding.data()), static_cast<int32_t>(bnr->padding.size()));
    bnr->imageData.resize(kBnrImageBytes);
    reader.Read(reinterpret_cast<char*>(bnr->imageData.data()), static_cast<int32_t>(kBnrImageBytes));

    const size_t remaining = meta.size - (0x20 + kBnrImageBytes);
    const size_t entryCount = remaining / kMetaBlockSize;
    std::vector<uint8_t> block(kMetaBlockSize);
    for (size_t i = 0; i < entryCount; ++i) {
        reader.Read(reinterpret_cast<char*>(block.data()), static_cast<int32_t>(kMetaBlockSize));
        BnrMeta entry;
        entry.shortName = ReadFixedString(block.data() + 0x00, 0x20);
        entry.shortMaker = ReadFixedString(block.data() + 0x20, 0x20);
        entry.longName = ReadFixedString(block.data() + 0x40, 0x40);
        entry.longMaker = ReadFixedString(block.data() + 0x80, 0x40);
        entry.description = ReadFixedString(block.data() + 0xC0, 0x80);
        bnr->entries.push_back(std::move(entry));
    }

    return bnr;
}

void ExportBnr(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any&) {
    auto bnr = std::static_pointer_cast<BnrFile>(asset);
    const uint32_t magic = (bnr->magic == kMagicBnr2) ? kMagicBnr2 : kMagicBnr1;
    WriteFourCC(writer, magic);
    WriteBytes(writer, bnr->padding.data(), bnr->padding.size());

    const size_t imageCopy = std::min(kBnrImageBytes, bnr->imageData.size());
    if (imageCopy > 0) WriteBytes(writer, bnr->imageData.data(), imageCopy);
    gcesfa::utils::WriteZeros(writer, kBnrImageBytes - imageCopy);

    const size_t count = bnr->entries.empty() ? 1 : bnr->entries.size();
    for (size_t i = 0; i < count; ++i) {
        const BnrMeta empty{};
        const BnrMeta& entry = i < bnr->entries.size() ? bnr->entries[i] : empty;
        WriteFixedString(writer, entry.shortName, 0x20);
        WriteFixedString(writer, entry.shortMaker, 0x20);
        WriteFixedString(writer, entry.longName, 0x40);
        WriteFixedString(writer, entry.longMaker, 0x40);
        WriteFixedString(writer, entry.description, 0x80);
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterBnr(esfa::interface::Registry& registry) {
    registry.RegisterReader("bnr", ParseBnr);
    registry.RegisterWriter("bnr", ExportBnr);
}

} // namespace gcesfa::formats
