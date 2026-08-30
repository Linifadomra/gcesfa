#include "gcesfa/formats/dat.hpp"

#include <algorithm>
#include <any>
#include <cctype>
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

struct DatFieldSwap {
    uint32_t offset;
    uint8_t width;
};

struct DatTableLayout {
    uint32_t stride;
    const DatFieldSwap* fields;
    size_t fieldCount;
};

const DatFieldSwap kFieldsStage[] = { {0x0A, 2}, {0x0C, 4}, {0x10, 4} };

const DatFieldSwap kFieldsRegion[] = {
    {0x02, 2}, {0x04, 4}, {0x08, 4}, {0x0C, 4}, {0x10, 4},
    {0x14, 4}, {0x18, 4}, {0x1C, 4}, {0x20, 4}, {0x24, 4}
};

const DatFieldSwap kFieldsPortal[] = { {0x0C, 2}, {0x10, 4}, {0x14, 4}, {0x18, 4} };

void SwapInPlace(uint8_t* p, uint8_t width)
{
    for (uint8_t i = 0; i < width / 2; ++i) {
        std::swap(p[i], p[width - 1 - i]);
    }
}

bool SwapAt(std::vector<uint8_t>& data, size_t offset, uint8_t width)
{
    if (offset + width > data.size()) {
        return false;
    }
    SwapInPlace(data.data() + offset, width);
    return true;
}

bool SwapCountedTable(std::vector<uint8_t>& data, uint32_t tableOffset, const DatTableLayout& layout)
{
    if (tableOffset >= data.size()) {
        return false;
    }

    const uint32_t count = data[tableOffset];
    const size_t base = static_cast<size_t>(tableOffset) + 4;

    if (base + static_cast<size_t>(count) * layout.stride > data.size()) {
        return false;
    }

    for (uint32_t e = 0; e < count; ++e) {
        const size_t entry = base + static_cast<size_t>(e) * layout.stride;
        for (size_t f = 0; f < layout.fieldCount; ++f) {
            SwapInPlace(data.data() + entry + layout.fields[f].offset, layout.fields[f].width);
        }
    }

    return true;
}

bool SwapRoomTable(std::vector<uint8_t>& data, uint32_t tableOffset)
{
    if (tableOffset >= data.size()) {
        return false;
    }

    const uint32_t count = data[tableOffset];
    size_t entry = static_cast<size_t>(tableOffset) + 4;

    for (uint32_t e = 0; e < count; ++e) {
        if (entry + 0x0B > data.size()) {
            return false;
        }

        const uint32_t roomCount = data[entry + 0x0A];
        size_t stride = 0x0B + static_cast<size_t>(roomCount);
        if ((roomCount % 2) == 0) {
            stride += 1;
        }

        if (entry + stride > data.size()) {
            return false;
        }

        SwapInPlace(data.data() + entry + 0x08, 2);
        entry += stride;
    }

    return true;
}

bool SwapFieldDat(std::vector<uint8_t>& data)
{
    if (data.size() < 0x18) {
        return false;
    }

    const uint32_t stageOffset = ReadBE32(data.data() + 0x04);
    const uint32_t regionOffset = ReadBE32(data.data() + 0x08);
    const uint32_t virtualOffset = ReadBE32(data.data() + 0x0C);
    const uint32_t roomOffset = ReadBE32(data.data() + 0x10);

    if (stageOffset >= data.size() || regionOffset >= data.size() ||
        virtualOffset >= data.size() || roomOffset >= data.size()) {
        return false;
    }

    for (uint32_t i = 0; i < 5; ++i) {
        SwapAt(data, static_cast<size_t>(i) * 4, 4);
    }

    SwapAt(data, 0x14, 2);
    SwapAt(data, 0x16, 2);

    const bool stageOk = SwapCountedTable(data, stageOffset, {0x14, kFieldsStage, 3});
    const bool regionOk = SwapCountedTable(data, regionOffset, {0x28, kFieldsRegion, 10});
    const bool roomOk = SwapRoomTable(data, roomOffset);

    return stageOk && regionOk && roomOk;
}

bool SwapPortalDat(std::vector<uint8_t>& data)
{
    if (data.size() < 0x0C) {
        return false;
    }

    const uint32_t count = data[0x08];
    if (0x0C + static_cast<size_t>(count) * 0x1C > data.size()) {
        return false;
    }

    for (uint32_t e = 0; e < count; ++e) {
        const size_t entry = 0x0C + static_cast<size_t>(e) * 0x1C;
        for (const DatFieldSwap& fld : kFieldsPortal) {
            SwapInPlace(data.data() + entry + fld.offset, fld.width);
        }
    }

    return true;
}

std::string ResourceName(const esfa::interface::AssetMeta& meta)
{
    std::string name = meta.sourceFile.filename().string();
    if (name.empty()) {
        name = meta.name;
    }
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return name;
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseDat(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto dat = std::make_shared<gcesfa::formats::DatFile>();

    dat->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(dat->data.data()), static_cast<int32_t>(meta.size));
    }

    if (reader.GetEndianness() == esfa::bit::Endianness::Native) {
        return dat;
    }

    const std::string name = ResourceName(meta);

    bool handled = true;
    if (name == "field.dat") {
        handled = SwapFieldDat(dat->data);
    } else if (name == "portal.dat") {
        handled = SwapPortalDat(dat->data);
    }

    if (!handled) {
        throw std::runtime_error("ParseDat: malformed field map data in '" + name + "'");
    }

    return dat;
}

void ExportDat(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto dat = std::static_pointer_cast<gcesfa::formats::DatFile>(asset);
    WriteBytes(writer, dat->data.data(), dat->data.size());
}

} // namespace

namespace gcesfa::formats {

void RegisterDat(esfa::interface::Registry& registry)
{
    registry.RegisterReader("dat", ParseDat);
    registry.RegisterWriter("dat", ExportDat);
}

} // namespace gcesfa::formats
