#include "gcesfa/formats/plc.hpp"

#include <any>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/stream.hpp"
#include "gcesfa/utils/writer_utils.hpp"

namespace {

using gcesfa::utils::WriteBytes;

void SwapInPlace(uint8_t* p, uint8_t width)
{
    for (uint8_t i = 0; i < width / 2; ++i) {
        const uint8_t tmp = p[i];
        p[i] = p[width - 1 - i];
        p[width - 1 - i] = tmp;
    }
}

bool SwapPlc(std::vector<uint8_t>& data)
{
    if (data.size() < 8) {
        return false;
    }

    const uint16_t codeSize = static_cast<uint16_t>((data[4] << 8) | data[5]);
    const uint16_t num = static_cast<uint16_t>((data[6] << 8) | data[7]);

    if (codeSize != 0x14) {
        return false;
    }

    if (8 + static_cast<size_t>(num) * codeSize > data.size()) {
        return false;
    }

    SwapInPlace(data.data() + 0x04, 2);
    SwapInPlace(data.data() + 0x06, 2);

    for (uint16_t i = 0; i < num; ++i) {
        const size_t entry = 8 + static_cast<size_t>(i) * codeSize;
        for (uint32_t f = 0; f < 5; ++f) {
            SwapInPlace(data.data() + entry + f * 4, 4);
        }
    }

    return true;
}

std::shared_ptr<esfa::interface::ParsedAsset> ParsePlc(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto plc = std::make_shared<gcesfa::formats::PlcFile>();

    plc->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(plc->data.data()), static_cast<int32_t>(meta.size));
    }

    if (reader.GetEndianness() == esfa::bit::Endianness::Native) {
        return plc;
    }

    if (!SwapPlc(plc->data)) {
        throw std::runtime_error("ParsePlc: malformed polygon code data");
    }

    return plc;
}

void ExportPlc(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto plc = std::static_pointer_cast<gcesfa::formats::PlcFile>(asset);
    WriteBytes(writer, plc->data.data(), plc->data.size());
}

} // namespace

namespace gcesfa::formats {

void RegisterPlc(esfa::interface::Registry& registry)
{
    registry.RegisterReader("plc", ParsePlc);
    registry.RegisterWriter("plc", ExportPlc);
}

} // namespace gcesfa::formats
