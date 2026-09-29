#include "gcesfa/formats/camera/canm.hpp"

#include <any>
#include <cstring>
#include <memory>
#include <stdexcept>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/stream.hpp"
#include "gcesfa/utils/writer_utils.hpp"

namespace {

constexpr size_t kMagicSize = 8;

std::shared_ptr<esfa::interface::ParsedAsset> ParseCanm(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    if (meta.size < kMagicSize) {
        throw std::runtime_error("ParseCanm: file shorter than header");
    }

    reader.Seek(0, esfa::stream::SeekOffsetType::Start);

    auto canm = std::make_shared<gcesfa::formats::CanmFile>();
    canm->data.resize(meta.size);
    reader.Read(reinterpret_cast<char*>(canm->data.data()), static_cast<int32_t>(meta.size));

    return canm;
}

void ExportCanm(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto canm = std::static_pointer_cast<gcesfa::formats::CanmFile>(asset);
    const bool swapToLE = (writer.GetEndianness() != esfa::bit::Endianness::Big);

    if (swapToLE) {
        uint8_t* data = canm->data.data();
        const size_t size = canm->data.size();

        for (size_t offset = kMagicSize; offset + sizeof(uint32_t) <= size; offset += sizeof(uint32_t)) {
            const uint32_t value = gcesfa::utils::ReadBE32(data + offset);
            std::memcpy(data + offset, &value, sizeof(value));
        }
    }

    writer.Write(reinterpret_cast<char*>(canm->data.data()), canm->data.size());
}

} // namespace

namespace gcesfa::formats {

void RegisterCanm(esfa::interface::Registry& registry)
{
    registry.RegisterReader("canm", ParseCanm);
    registry.RegisterWriter("canm", ExportCanm);
}

} // namespace gcesfa::formats
