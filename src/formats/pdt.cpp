/**
 * @file pdt.cpp
 *
 * Reader/writer for the .pdt (MSM streamed-audio side file) format.
 */

#include "gcesfa/formats/pdt.hpp"

#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

constexpr std::size_t kPdtHeaderSize = 0x20;

std::shared_ptr<esfa::interface::ParsedAsset> ParsePdt(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto pdt = std::make_shared<PdtContainer>();

    pdt->header.version           = reader.ReadInt16();
    pdt->header.streamMax         = reader.ReadInt16();
    pdt->header.chanMax           = reader.ReadInt32();
    pdt->header.sampleFrq         = reader.ReadInt32();
    pdt->header.maxBufs           = reader.ReadInt32();
    pdt->header.streamPackListOfs = reader.ReadUInt32();
    pdt->header.adpcmParamOfs     = reader.ReadUInt32();
    pdt->header.streamPackOfs     = reader.ReadUInt32();
    pdt->header.sampleOfs         = reader.ReadUInt32();

    if (meta.size > kPdtHeaderSize)
    {
        pdt->bodyRaw.resize(meta.size - kPdtHeaderSize);
        reader.Read(reinterpret_cast<char*>(pdt->bodyRaw.data()),
                    static_cast<int32_t>(pdt->bodyRaw.size()));
    }

    return pdt;
}

void ExportPdt(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto pdt = std::static_pointer_cast<PdtContainer>(asset);

    writer.Write(pdt->header.version);
    writer.Write(pdt->header.streamMax);
    writer.Write(pdt->header.chanMax);
    writer.Write(pdt->header.sampleFrq);
    writer.Write(pdt->header.maxBufs);
    writer.Write(pdt->header.streamPackListOfs);
    writer.Write(pdt->header.adpcmParamOfs);
    writer.Write(pdt->header.streamPackOfs);
    writer.Write(pdt->header.sampleOfs);

    if (!pdt->bodyRaw.empty())
    {
        writer.Write(reinterpret_cast<char*>(pdt->bodyRaw.data()), pdt->bodyRaw.size());
    }
}

void RegisterPdt(esfa::interface::Registry& registry)
{
    registry.RegisterReader("pdt", ParsePdt);
    registry.RegisterWriter("pdt", ExportPdt);
}

} // namespace gcesfa::formats
