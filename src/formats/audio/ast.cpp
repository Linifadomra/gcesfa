/**
 * @file ast.cpp
 *
 * Parser and writer for the Nintendo STRM / ADP (.ast) multi-channel audio stream.
 *
 */

#include "gcesfa/formats/audio/ast.hpp"
#include "gcesfa/utils/endian_utils.hpp"

#include <any>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/stream.hpp"

namespace {

using gcesfa::utils::ReadU16;
using gcesfa::utils::ReadU32;

constexpr size_t kHeaderSize      = 0x40;
constexpr size_t kBlockHeaderSize = 0x20;

std::shared_ptr<esfa::interface::ParsedAsset> ParseAst(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto file = std::make_shared<gcesfa::formats::AstFile>();
    file->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(file->data.data()),
                    static_cast<int32_t>(meta.size));
    }

    const uint8_t* bytes = file->data.data();
    const size_t size = file->data.size();
    if (size < kHeaderSize || std::memcmp(bytes, "STRM", 4) != 0) {
        return file;
    }

    file->format       = ReadU16(bytes + 0x08, true);
    file->channels     = ReadU16(bytes + 0x0C, true);
    file->loopFlag     = ReadU16(bytes + 0x0E, true);
    file->sampleRate   = ReadU32(bytes + 0x10, true);
    file->totalSamples = ReadU32(bytes + 0x14, true);
    file->loopStart    = ReadU32(bytes + 0x18, true);
    file->loopEnd      = ReadU32(bytes + 0x1C, true);
    file->blockSize    = ReadU32(bytes + 0x20, true);

    if (file->channels == 0 || file->channels > 8 || file->blockSize == 0 || file->blockSize > 0x10000) {
        return file;
    }
    if (file->sampleRate == 0) file->sampleRate = 32000;

    const size_t stride = kBlockHeaderSize + static_cast<size_t>(file->blockSize) * file->channels;
    if (size > kHeaderSize) {
        file->blockCount = (size - kHeaderSize) / stride;
    }

    return file;
}

void ExportAst(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto file = std::static_pointer_cast<gcesfa::formats::AstFile>(asset);
    if (!file->data.empty()) {
        writer.Write(reinterpret_cast<char*>(file->data.data()), file->data.size());
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterAst(esfa::interface::Registry& registry)
{
    registry.RegisterReader("ast", ParseAst);
    registry.RegisterWriter("ast", ExportAst);
}

} // namespace gcesfa::formats
