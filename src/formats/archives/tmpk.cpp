#include "gcesfa/formats/archives/tmpk.hpp"
#include "gcesfa/logger.hpp"
#include "gcesfa/utils/writer_utils.hpp"
#include "gcesfa/utils/error_utils.hpp"
#include "gcesfa/utils/mmap.hpp"
#include "gcesfa/context.hpp"
#include "gcesfa/logger.hpp"
#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "esfa/processing/stream/memory_view_stream.hpp"

namespace {
static std::string GetExtension(std::string_view filename) {
    auto dot = filename.rfind('.');
    if (dot == std::string_view::npos || dot + 1 >= filename.size()) {
        return "";
    }
    std::string ext(filename.substr(dot + 1));
    for (char& c : ext) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return ext;
}

std::shared_ptr<gcesfa::formats::TmpkArchive> ParseTmpkToc(esfa::binary::Reader& reader) {
    auto archive = std::make_shared<gcesfa::formats::TmpkArchive>();
    archive->magic = reader.ReadUInt32();
    if (archive->magic != 0x544D504B) {
        throw std::runtime_error("ParseTmpk: File Magick must be 'TMPK'");
    }

    archive->file_count = reader.ReadUInt32();
    archive->padding = reader.ReadUInt64();
    archive->files.resize(archive->file_count);

    for (uint32_t i = 0; i < archive->file_count; i++) {
        gcesfa::formats::TmpkFileEntry& curr = archive->files[i];
        curr.name_offset = reader.ReadUInt32();
        curr.file_offset = reader.ReadUInt32();
        curr.file_size   = reader.ReadUInt32();
        curr.data.resize(curr.file_size);
        curr.padding     = reader.ReadUInt32();
    }

    for (uint32_t i = 0; i < archive->file_count; i++) {
        gcesfa::formats::TmpkFileEntry& curr = archive->files[i];
        reader.Seek(curr.name_offset, esfa::stream::SeekOffsetType::Start);
        std::string name;
        char ch;
        while ((ch = reader.ReadChar()) != '\0') {
            name += ch;
        }
        curr.name = std::move(name);

        reader.Seek(curr.file_offset, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(curr.data.data()), static_cast<int32_t>(curr.file_size));
    }

    return archive;
}

} // namespace

std::shared_ptr<gcesfa::formats::TmpkArchive> gcesfa::formats::ParseTmpkToc(esfa::binary::Reader& reader) {
    return ::ParseTmpkToc(reader);
}

namespace {

std::shared_ptr<esfa::interface::ParsedAsset> 
    ParseTmpk(
        esfa::binary::Reader& reader, 
        const esfa::interface::AssetMeta& meta, 
        esfa::interface::AssetContext& ctx
) {
    auto archive = ParseTmpkToc(reader);
    esfa::interface::Registry* registry = nullptr;
    try {
        registry = &gcesfa::GetRegistry(ctx);
    } catch (...) {
        registry = nullptr;
    }

    for (uint32_t i = 0; i < archive->file_count; i++) {
        gcesfa::formats::TmpkFileEntry& curr = archive->files[i];

        auto ext = GetExtension(curr.name);
        if (!ext.empty() && registry->ContainsReader(ext) && registry->ContainsWriter(ext)) {
                try {
                    gcesfa::log(
                        gcesfa::LogLevel::Debug,
                        "[GCESFA] TMPK swapping nested asset '%s' (%s)",
                        curr.name.c_str(), ext.c_str());

                    auto inStream = std::make_shared<esfa::stream::MemoryViewStream>(curr.data.data(), curr.data.size());
                    esfa::binary::Reader innerReader(inStream);
                    innerReader.SetEndianness(reader.GetEndianness());

                    esfa::interface::AssetMeta innerMeta;
                    innerMeta.name = ext;
                    innerMeta.offset = 0;
                    innerMeta.size = static_cast<uint32_t>(curr.data.size());
                    innerMeta.sourceFile = meta.sourceFile / gcesfa::utils::EscapeName(curr.name);

                    std::any innerCtx = ctx;
                    auto innerParsed = registry->Parse(ext, innerReader, innerMeta, innerCtx);

                    auto outStream = std::make_shared<esfa::stream::MemoryStream>();
                    esfa::binary::Writer innerWriter(outStream);
                    innerWriter.SetEndianness(esfa::bit::Endianness::Native);

                    registry->Export(ext, innerWriter, innerParsed, innerCtx);
                    innerWriter.Close();

                    curr.data.clear();
                    curr.data = outStream->GetBuffer();
                    curr.file_size = static_cast<uint32_t>(curr.data.size());

                    gcesfa::log(
                        gcesfa::LogLevel::Debug,
                        "[GCESFA] TMPK nested asset '%s' (%s) swapped -> %zu bytes",
                        curr.name.c_str(), ext.c_str(), curr.data.size());
                } catch (const std::exception& e) {
                    std::string fourcc = gcesfa::utils::FormatFourCCFromBytes(curr.data.data(), curr.data.size());
                    gcesfa::log(
                        gcesfa::LogLevel::Warning,
                        "[GCESFA] Failed to swap nested asset on TMPK (format: '%s', path: '%s', offset: 0x%X (%u), FourCC: %s): %s",
                        ext.c_str(),
                        (meta.sourceFile / gcesfa::utils::EscapeName(curr.name)).string().c_str(),
                        curr.file_offset, curr.file_offset,
                        fourcc.c_str(),
                        e.what());
                }
            } else {
                gcesfa::log(gcesfa::LogLevel::Debug, "Unknown nested file: %s", curr.name.c_str());
            }
    }


    return archive;
}

void WriteTmpk(
        esfa::binary::Writer& writer, 
        std::shared_ptr<esfa::interface::ParsedAsset> asset, 
        esfa::interface::AssetContext&
    ) {
    auto archive = std::static_pointer_cast<gcesfa::formats::TmpkArchive>(asset);

    writer.Write(0x544D504B);
    writer.Write(archive->file_count);
    writer.Write(archive->padding);
    for(uint32_t i = 0; i < archive->file_count; i++) {
        gcesfa::formats::TmpkFileEntry& curr = archive->files[i];
        writer.Write(curr.name_offset);
        writer.Write(curr.file_offset);
        writer.Write(curr.file_size);
        writer.Write(curr.padding);
    }


    for(uint32_t i = 0; i < archive->file_count; i++) {
        gcesfa::formats::TmpkFileEntry& curr = archive->files[i];

        writer.Seek(curr.name_offset, esfa::stream::SeekOffsetType::Start);
        writer.Write(curr.name.data(), curr.name.size());
            
        writer.Seek(curr.file_offset, esfa::stream::SeekOffsetType::Start);
        writer.Write(reinterpret_cast<char*> (curr.data.data()), curr.file_size);
    }
}

}

void gcesfa::formats::RegisterTmpk(esfa::interface::Registry& registry) {
    registry.RegisterReader("pack", ParseTmpk);
    registry.RegisterWriter("pack", WriteTmpk);
}
