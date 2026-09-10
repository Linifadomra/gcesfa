#include "gcesfa/formats/scene/plc.hpp"

#include <any>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/stream.hpp"

namespace {

std::string TagToString(uint32_t tag)
{
    std::string out;
    for (int shift = 24; shift >= 0; shift -= 8) {
        const char ch = static_cast<char>((tag >> shift) & 0xFFu);
        out.push_back((ch >= 0x20 && ch < 0x7F) ? ch : '?');
    }
    return out;
}

void ValidatePlcHeader(const gcesfa::formats::PlcHeader& header, size_t fileSize)
{
    if (header.magic != gcesfa::formats::kPlcMagic) {
        throw std::runtime_error(
            "ParsePlc: bad magic, expected 'SPLC', found '" + TagToString(header.magic) + "'");
    }

    if (header.codeSize != gcesfa::formats::kPlcCodeSize) {
        throw std::runtime_error(
            "ParsePlc: bad code size, expected " +
            std::to_string(gcesfa::formats::kPlcCodeSize) + ", found " +
            std::to_string(header.codeSize));
    }

    const size_t expectedSize =
        sizeof(gcesfa::formats::PlcHeader) +
        static_cast<size_t>(header.entryCount) * sizeof(gcesfa::formats::PlcEntry);

    if (expectedSize > fileSize) {
        throw std::runtime_error(
            "ParsePlc: file size " + std::to_string(fileSize) +
            " is smaller than header entry count " + std::to_string(header.entryCount));
    }
}

std::shared_ptr<esfa::interface::ParsedAsset> ParsePlc(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    if (meta.size < sizeof(gcesfa::formats::PlcHeader)) {
        throw std::runtime_error("ParsePlc: file shorter than header");
    }

    reader.Seek(0, esfa::stream::SeekOffsetType::Start);

    auto plc = std::make_shared<gcesfa::formats::PlcFile>();
    plc->header.magic = reader.ReadUInt32();
    plc->header.codeSize = reader.ReadUInt16();
    plc->header.entryCount = reader.ReadUInt16();

    ValidatePlcHeader(plc->header, meta.size);

    plc->entries.resize(plc->header.entryCount);
    for (auto& entry : plc->entries) {
        entry.code0 = reader.ReadUInt32();
        entry.code1 = reader.ReadUInt32();
        entry.code2 = reader.ReadUInt32();
        entry.code3 = reader.ReadUInt32();
        entry.code4 = reader.ReadUInt32();
    }

    const size_t consumed =
        sizeof(gcesfa::formats::PlcHeader) +
        plc->entries.size() * sizeof(gcesfa::formats::PlcEntry);
    if (meta.size > consumed) {
        plc->trailing.resize(meta.size - consumed);
        reader.Read(reinterpret_cast<char*>(plc->trailing.data()),
                    static_cast<int32_t>(plc->trailing.size()));
    }

    return plc;
}

void ExportPlc(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto plc = std::static_pointer_cast<gcesfa::formats::PlcFile>(asset);

    ValidatePlcHeader(
        plc->header,
        sizeof(gcesfa::formats::PlcHeader) +
            plc->entries.size() * sizeof(gcesfa::formats::PlcEntry));

    if (plc->header.entryCount != plc->entries.size()) {
        throw std::runtime_error("ExportPlc: header entry count does not match entries vector");
    }

    writer.Write(plc->header.magic);
    writer.Write(plc->header.codeSize);
    writer.Write(plc->header.entryCount);

    for (const auto& entry : plc->entries) {
        writer.Write(entry.code0);
        writer.Write(entry.code1);
        writer.Write(entry.code2);
        writer.Write(entry.code3);
        writer.Write(entry.code4);
    }

    if (!plc->trailing.empty()) {
        writer.Write(reinterpret_cast<char*>(plc->trailing.data()),
                     plc->trailing.size());
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterPlc(esfa::interface::Registry& registry)
{
    registry.RegisterReader("plc", ParsePlc);
    registry.RegisterWriter("plc", ExportPlc);
}

} // namespace gcesfa::formats
