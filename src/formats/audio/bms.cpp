/**
 * @file bms.cpp
 *
 * Reader/writer for the .bms sequence format and the GameCube JAS command table.
 */

#include "gcesfa/formats/audio/bms.hpp"
#include "gcesfa/utils/writer_utils.hpp"

#include <any>
#include <memory>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"

namespace {

using gcesfa::formats::JasCommandInfo;

constexpr JasCommandInfo kJasCommands[96] = {
    {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000},
    {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000},
    {0, 0x0000}, {3, 0x0000}, {1, 0x0000}, {4, 0x0040}, {1, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000},
    {2, 0x0000}, {2, 0x0004}, {3, 0x0010}, {3, 0x0014}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000},
    {0, 0x0000}, {2, 0x0008}, {1, 0x0000}, {1, 0x0002}, {2, 0x0008}, {0, 0x0000}, {1, 0x0000}, {1, 0x0002},
    {2, 0x0008}, {2, 0x000B}, {2, 0x000B}, {1, 0x0001}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000},
    {2, 0x0000}, {2, 0x000C}, {1, 0x0000}, {1, 0x0000}, {2, 0x000C}, {2, 0x000C}, {2, 0x0000}, {2, 0x0000},
    {2, 0x0004}, {3, 0x0030}, {3, 0x0010}, {2, 0x0000}, {4, 0x00E0}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000},
    {1, 0x0001}, {1, 0x0001}, {1, 0x0000}, {1, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {2, 0x0004},
    {2, 0x0008}, {5, 0x0155}, {2, 0x0004}, {1, 0x0000}, {4, 0x0055}, {1, 0x0002}, {0, 0x0000}, {0, 0x0000},
    {0, 0x0000}, {1, 0x0000}, {0, 0x0000}, {1, 0x0002}, {1, 0x0001}, {1, 0x0001}, {0, 0x0000}, {0, 0x0000},
    {2, 0x0004}, {1, 0x0001}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000}, {0, 0x0000},
};

std::shared_ptr<esfa::interface::ParsedAsset> ParseBms(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto file = std::make_shared<gcesfa::formats::BmsFile>();
    file->bytes.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(file->bytes.data()), static_cast<int32_t>(meta.size));
    }
    return file;
}

void ExportBms(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto file = std::static_pointer_cast<gcesfa::formats::BmsFile>(asset);
    gcesfa::utils::WriteBytes(writer, file->bytes.data(), file->bytes.size());
}

} // namespace

namespace gcesfa::formats {

const JasCommandInfo* FindJasCommand(uint8_t opcode)
{
    if (opcode < 0xA0) {
        return nullptr;
    }
    return &kJasCommands[opcode - 0xA0];
}

void RegisterBms(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bms", ParseBms);
    registry.RegisterWriter("bms", ExportBms);
}

} // namespace gcesfa::formats
