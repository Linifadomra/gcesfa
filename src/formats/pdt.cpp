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

    // streamMax == 0 means there's no stream data at all
    if (pdt->header.streamMax == 0)
    {
        if (meta.size > PdtContainer::kHeaderSize)
        {
            pdt->sampleData.resize(meta.size - PdtContainer::kHeaderSize);
            reader.Seek(PdtContainer::kHeaderSize, esfa::stream::SeekOffsetType::Start);
            reader.Read(reinterpret_cast<char*>(pdt->sampleData.data()),
                        static_cast<int32_t>(pdt->sampleData.size()));
        }
        return pdt;
    }

    // streamPackList: flat u32 array, one entry per stream
    {
        uint32_t count = (pdt->header.adpcmParamOfs - pdt->header.streamPackListOfs) / sizeof(uint32_t);
        pdt->streamPackList.resize(count);

        reader.Seek(pdt->header.streamPackListOfs, esfa::stream::SeekOffsetType::Start);
        for (uint32_t i = 0; i < count; ++i)
        {
            pdt->streamPackList[i] = reader.ReadUInt32();
        }
    }

    // adpcmParam: array of SND_ADPCMSTREAM_INFO, 0x20 bytes each
    {
        uint32_t count = (pdt->header.streamPackOfs - pdt->header.adpcmParamOfs) /
                          static_cast<uint32_t>(PdtContainer::kAdpcmInfoEntrySize);
        pdt->adpcmParams.resize(count);

        reader.Seek(pdt->header.adpcmParamOfs, esfa::stream::SeekOffsetType::Start);
        for (uint32_t i = 0; i < count; ++i)
        {
            for (int16_t& coef : pdt->adpcmParams[i].coefTab)
            {
                coef = reader.ReadInt16();
            }
        }
    }

    // streamPack: array of MSM_STREAM_PACK, 0x20 bytes each
    {
        uint32_t count = (pdt->header.sampleOfs - pdt->header.streamPackOfs) /
                          static_cast<uint32_t>(PdtContainer::kStreamPackEntrySize);
        pdt->streamPacks.resize(count);

        reader.Seek(pdt->header.streamPackOfs, esfa::stream::SeekOffsetType::Start);
        for (uint32_t i = 0; i < count; ++i)
        {
            PdtStreamPack& pack = pdt->streamPacks[i];

            pack.flag = reader.ReadByte();
            pack.vol  = reader.ReadByte();
            pack.pan  = reader.ReadByte();
            pack.span = reader.ReadByte();
            pack.auxA = reader.ReadByte();
            pack.auxB = reader.ReadByte();
            pack.frq  = reader.ReadUInt16();
            pack.loopOfsEnd   = reader.ReadUInt32();
            pack.loopOfsStart = reader.ReadUInt32();

            for (auto& stream : pack.stream)
            {
                stream.sampleOffset  = reader.ReadInt32();
                stream.adpcmParamIdx = reader.ReadInt16();
                stream.pad           = reader.ReadUInt16();
            }
        }
    }

    // sample data: raw ADPCM audio, never swapped
    {
        uint32_t rawSize = static_cast<uint32_t>(meta.size) - pdt->header.sampleOfs;
        pdt->sampleData.resize(rawSize);

        reader.Seek(pdt->header.sampleOfs, esfa::stream::SeekOffsetType::Start);
        if (rawSize > 0)
        {
            reader.Read(reinterpret_cast<char*>(pdt->sampleData.data()),
                        static_cast<int32_t>(rawSize));
        }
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

    if (pdt->header.streamMax == 0)
    {
        if (!pdt->sampleData.empty())
        {
            writer.Seek(static_cast<int64_t>(PdtContainer::kHeaderSize),
                        esfa::stream::SeekOffsetType::Start);
            writer.Write(reinterpret_cast<char*>(pdt->sampleData.data()), pdt->sampleData.size());
        }
        return;
    }

    writer.Seek(static_cast<int64_t>(pdt->header.streamPackListOfs),
                esfa::stream::SeekOffsetType::Start);
    for (uint32_t entry : pdt->streamPackList)
    {
        writer.Write(entry);
    }

    writer.Seek(static_cast<int64_t>(pdt->header.adpcmParamOfs),
                esfa::stream::SeekOffsetType::Start);
    for (const PdtAdpcmInfo& adpcmInfo : pdt->adpcmParams)
    {
        for (int16_t coef : adpcmInfo.coefTab)
        {
            writer.Write(coef);
        }
    }

    writer.Seek(static_cast<int64_t>(pdt->header.streamPackOfs),
                esfa::stream::SeekOffsetType::Start);
    for (const PdtStreamPack& pack : pdt->streamPacks)
    {
        writer.Write(pack.flag);
        writer.Write(pack.vol);
        writer.Write(pack.pan);
        writer.Write(pack.span);
        writer.Write(pack.auxA);
        writer.Write(pack.auxB);
        writer.Write(pack.frq);
        writer.Write(pack.loopOfsEnd);
        writer.Write(pack.loopOfsStart);

        for (const PdtStream& stream : pack.stream)
        {
            writer.Write(stream.sampleOffset);
            writer.Write(stream.adpcmParamIdx);
            writer.Write(stream.pad);
        }
    }

    writer.Seek(static_cast<int64_t>(pdt->header.sampleOfs), esfa::stream::SeekOffsetType::Start);
    if (!pdt->sampleData.empty())
    {
        writer.Write(reinterpret_cast<char*>(pdt->sampleData.data()), pdt->sampleData.size());
    }
}

void RegisterPdt(esfa::interface::Registry& registry)
{
    registry.RegisterReader("pdt", ParsePdt);
    registry.RegisterWriter("pdt", ExportPdt);
}

} // namespace gcesfa::formats
