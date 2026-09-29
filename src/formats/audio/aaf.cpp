/**
 * @file aaf.cpp
 *
 * In place byte swapper and reader/writer for the JAudio init data (.aaf) container.
 */

#include "gcesfa/formats/audio/aaf.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"

namespace {

using namespace gcesfa::formats;

constexpr uint32_t kTagEnd = 0;        // End of the tag stream
constexpr uint32_t kTagBst = 1;        // BST (Binary Sound Table) pointer
constexpr uint32_t kTagIbnkTable = 2;  // IBNK (instrument bank) pointer table, inline
constexpr uint32_t kTagWsysTable = 3;  // WSYS (wave system) pointer table, inline
constexpr uint32_t kTagBsc = 4;        // BSC (Binary Sequence Collection) pointer
constexpr uint32_t kTagBsm = 5;        // BSM (Binary Stream Map) pointer
constexpr uint32_t kTagSoundScene = 6; // Sound scene table
constexpr uint32_t kTagFxScene = 7;    // DSP FX scene blob
constexpr uint32_t kTagRaw = 8;        // Raw blob

constexpr size_t kPointerRecordWords = 3; // offset, size, type/flags
constexpr size_t kFxHeaderWords = 5;      // sceneMax and the four buffer maxima
constexpr size_t kFxSceneOffset = 0x14;   // Byte offset of the scene offset table
constexpr size_t kFxLinesPerScene = 4;    // FxlineConfig_ entries per scene
constexpr size_t kFxLineSize = 0x20;      // sizeof(JASDsp::FxlineConfig_)

void Require(size_t size, size_t offset, size_t length, const char* what)
{
    if (offset > size || length > size - offset)
    {
        throw std::runtime_error(
            std::string("AAF ") + what + " at offset " + std::to_string(offset) +
            " needs " + std::to_string(length) + " bytes but the blob is only " +
            std::to_string(size) + " bytes long");
    }
}

uint32_t LoadU32(const uint8_t* field, bool bigEndian)
{
    if (bigEndian)
    {
        return (static_cast<uint32_t>(field[0]) << 24) |
               (static_cast<uint32_t>(field[1]) << 16) |
               (static_cast<uint32_t>(field[2]) << 8) |
               static_cast<uint32_t>(field[3]);
    }

    return (static_cast<uint32_t>(field[3]) << 24) |
           (static_cast<uint32_t>(field[2]) << 16) |
           (static_cast<uint32_t>(field[1]) << 8) |
           static_cast<uint32_t>(field[0]);
}

void SwapU32(uint8_t* field)
{
    std::swap(field[0], field[3]);
    std::swap(field[1], field[2]);
}

void SwapU16(uint8_t* field)
{
    std::swap(field[0], field[1]);
}

// Tag 6: sound scene table.
void SwapSoundScene(uint8_t* data, size_t size, uint32_t blobOffset, uint32_t blobSize, bool bigEndian)
{
    Require(size, blobOffset, blobSize, "sound scene blob");

    if (blobSize < 4)
    {
        throw std::runtime_error("AAF sound scene blob is smaller than its scene count word");
    }

    const uint32_t sceneCount = LoadU32(data + blobOffset, bigEndian);
    const size_t tableBytes = (static_cast<size_t>(sceneCount) + 1) * 4;

    if (tableBytes > blobSize)
    {
        throw std::runtime_error(
            "AAF sound scene blob declares " + std::to_string(sceneCount) +
            " scenes but is only " + std::to_string(blobSize) + " bytes long");
    }

    for (size_t i = 0; i < sceneCount + 1; ++i)
    {
        SwapU32(data + blobOffset + i * 4);
    }
}

// Tag 7: DSP FX scene blob.
void SwapFxScene(uint8_t* data, size_t size, uint32_t blobOffset, uint32_t blobSize, bool bigEndian)
{
    Require(size, blobOffset, blobSize, "fx scene blob");

    const size_t headerBytes = kFxHeaderWords * 4;
    if (blobSize < headerBytes + 4)
    {
        throw std::runtime_error("AAF fx scene blob is too small to hold its header and scene table");
    }

    const uint32_t sceneCount = LoadU32(data + blobOffset, bigEndian);
    const size_t offsetsBase = blobOffset + kFxSceneOffset;
    const size_t offsetsBytes = static_cast<size_t>(sceneCount) * 4;

    if (kFxSceneOffset + offsetsBytes > blobSize)
    {
        throw std::runtime_error(
            "AAF fx scene blob declares " + std::to_string(sceneCount) +
            " scenes but is only " + std::to_string(blobSize) + " bytes long");
    }

    std::vector<uint32_t> sceneOffsets(sceneCount);
    for (uint32_t i = 0; i < sceneCount; ++i)
    {
        sceneOffsets[i] = LoadU32(data + offsetsBase + i * 4, bigEndian);
    }

    for (size_t i = 0; i < kFxHeaderWords; ++i)
    {
        SwapU32(data + blobOffset + i * 4);
    }

    for (uint32_t i = 0; i < sceneCount; ++i)
    {
        SwapU32(data + offsetsBase + i * 4);
    }

    for (uint32_t i = 0; i < sceneCount; ++i)
    {
        const size_t scene = blobOffset + sceneOffsets[i];

        if (scene < blobOffset || scene > blobOffset + blobSize)
        {
            throw std::runtime_error("AAF fx scene offset lies outside its blob");
        }

        for (size_t line = 0; line < kFxLinesPerScene; ++line)
        {
            const size_t config = scene + line * kFxLineSize;

            if (config > blobOffset + blobSize || kFxLineSize > (blobOffset + blobSize) - config)
            {
                throw std::runtime_error("AAF fx line runs past the end of its blob");
            }

            SwapU16(data + config + 0x02); // _02
            SwapU16(data + config + 0x04); // _04
            SwapU16(data + config + 0x06); // _06
            SwapU16(data + config + 0x08); // _08
            SwapU16(data + config + 0x0A); // _0A
            SwapU32(data + config + 0x0C); // mBufferCount

            for (size_t j = 0; j < 8; ++j)
            {
                SwapU16(data + config + 0x10 + j * 2); // _10[8]
            }
        }
    }
}

} // namespace

namespace gcesfa::formats {

void SwapAafInPlace(uint8_t* data, size_t size, bool dataIsBigEndian)
{
    if (data == nullptr)
    {
        throw std::runtime_error("AAF swap called with a null data pointer");
    }

    const size_t wordCount = size / 4;

    size_t word = 0;
    while (true)
    {
        Require(size, word * 4, 4, "tag word");

        const uint32_t tag = LoadU32(data + word * 4, dataIsBigEndian);
        SwapU32(data + word * 4);
        ++word;

        switch (tag)
        {
        case kTagEnd:
            return;

        case kTagBst:
        case kTagBsc:
        case kTagBsm:
        case kTagSoundScene:
        case kTagFxScene:
        case kTagRaw: {
            Require(size, word * 4, kPointerRecordWords * 4, "pointer record arguments");

            const uint32_t blobOffset = LoadU32(data + word * 4, dataIsBigEndian);
            const uint32_t blobSize = LoadU32(data + (word + 1) * 4, dataIsBigEndian);

            SwapU32(data + word * 4);
            SwapU32(data + (word + 1) * 4);
            SwapU32(data + (word + 2) * 4);
            word += kPointerRecordWords;

            if (tag == kTagSoundScene)
            {
                SwapSoundScene(data, size, blobOffset, blobSize, dataIsBigEndian);
            }
            else if (tag == kTagFxScene)
            {
                SwapFxScene(data, size, blobOffset, blobSize, dataIsBigEndian);
            }
            break;
        }

        case kTagIbnkTable:
        case kTagWsysTable: {
            // IBNK/WSYS pointer table, terminated by a zero offset.
            while (true)
            {
                Require(size, word * 4, 4, "bank/wave pointer table");

                const uint32_t first = LoadU32(data + word * 4, dataIsBigEndian);

                if (first == 0)
                {
                    SwapU32(data + word * 4);
                    ++word;
                    break;
                }

                Require(size, word * 4, kPointerRecordWords * 4, "bank/wave pointer table entry");

                SwapU32(data + word * 4);
                SwapU32(data + (word + 1) * 4);
                SwapU32(data + (word + 2) * 4);
                word += kPointerRecordWords;
            }
            break;
        }

        default:
            // Unknown tags skip words until a zero terminator, swapping each as read.
            while (true)
            {
                Require(size, word * 4, 4, "unknown record body");

                const uint32_t value = LoadU32(data + word * 4, dataIsBigEndian);
                SwapU32(data + word * 4);
                ++word;

                if (value == 0)
                {
                    break;
                }
            }
            break;
        }

        if (word > wordCount)
        {
            throw std::runtime_error("AAF command stream ran past the end of the blob");
        }
    }
}

} // namespace gcesfa::formats

namespace {

std::shared_ptr<esfa::interface::ParsedAsset> ParseAaf(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    const bool sourceIsBigEndian = reader.GetEndianness() == esfa::bit::Endianness::Big;

    std::vector<uint8_t> file(meta.size);
    if (meta.size > 0)
    {
        reader.Read(
            reinterpret_cast<char*>(file.data()),
            static_cast<int32_t>(meta.size));
    }

    if (sourceIsBigEndian)
    {
        gcesfa::formats::SwapAafInPlace(file.data(), file.size(), true);
    }

    auto aaf = std::make_shared<AafFile>();
    const size_t wordCount = file.size() / 4;

    size_t word = 0;
    bool ended = false;

    while (!ended)
    {
        Require(file.size(), word * 4, 4, "tag word");

        const uint32_t tag = LoadU32(file.data() + word * 4, false);
        ++word;

        AafRecord record;
        record.tag = static_cast<AafTag>(tag);

        switch (tag)
        {
        case AafTag_End:
            ended = true;
            break;

        case AafTag_Bst:
        case AafTag_Bsc:
        case AafTag_Bsm:
        case AafTag_SoundScene:
        case AafTag_FxScene:
        case AafTag_Raw:
            Require(file.size(), word * 4, kPointerRecordWords * 4, "pointer record arguments");
            record.pointer.offset = LoadU32(file.data() + word * 4, false);
            record.pointer.size = LoadU32(file.data() + (word + 1) * 4, false);
            record.pointer.type = LoadU32(file.data() + (word + 2) * 4, false);
            word += kPointerRecordWords;
            break;

        case AafTag_IbnkTable:
        case AafTag_WsysTable:
            while (true)
            {
                Require(file.size(), word * 4, 4, "pointer table");

                const uint32_t offset = LoadU32(file.data() + word * 4, false);
                if (offset == 0)
                {
                    ++word;
                    break;
                }

                Require(file.size(), word * 4, kPointerRecordWords * 4, "pointer table entry");

                AafPointer entry;
                entry.offset = offset;
                entry.size = LoadU32(file.data() + (word + 1) * 4, false);
                entry.type = LoadU32(file.data() + (word + 2) * 4, false);
                record.table.push_back(entry);
                word += kPointerRecordWords;
            }
            break;

        default:
            while (true)
            {
                Require(file.size(), word * 4, 4, "unknown record body");

                const uint32_t value = LoadU32(file.data() + word * 4, false);
                record.opaque.push_back(value);
                ++word;

                if (value == 0)
                {
                    break;
                }
            }
            break;
        }

        aaf->records.push_back(std::move(record));

        if (word > wordCount)
        {
            throw std::runtime_error("AAF tag stream ran past the end of the blob");
        }
    }

    const size_t streamEnd = word * 4;
    aaf->streamSize = static_cast<uint32_t>(streamEnd);
    aaf->payload.assign(file.begin() + static_cast<std::ptrdiff_t>(streamEnd), file.end());

    return aaf;
}

void ExportAaf(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto aaf = std::static_pointer_cast<AafFile>(asset);

    std::vector<uint8_t> payload = aaf->payload;

    if (writer.GetEndianness() == esfa::bit::Endianness::Big)
    {
        for (const AafRecord& record : aaf->records)
        {
            if (record.tag != AafTag_SoundScene && record.tag != AafTag_FxScene)
            {
                continue;
            }

            if (record.pointer.offset < aaf->streamSize)
            {
                throw std::runtime_error("AAF sub-blob offset lies inside the tag stream");
            }

            const uint32_t relative = record.pointer.offset - aaf->streamSize;

            if (record.tag == AafTag_SoundScene)
            {
                SwapSoundScene(payload.data(), payload.size(), relative, record.pointer.size, false);
            }
            else
            {
                SwapFxScene(payload.data(), payload.size(), relative, record.pointer.size, false);
            }
        }
    }

    for (const AafRecord& record : aaf->records)
    {
        writer.Write(static_cast<uint32_t>(record.tag));

        switch (record.tag)
        {
        case AafTag_End:
            break;

        case AafTag_Bst:
        case AafTag_Bsc:
        case AafTag_Bsm:
        case AafTag_SoundScene:
        case AafTag_FxScene:
        case AafTag_Raw:
            writer.Write(record.pointer.offset);
            writer.Write(record.pointer.size);
            writer.Write(record.pointer.type);
            break;

        case AafTag_IbnkTable:
        case AafTag_WsysTable:
            for (const AafPointer& entry : record.table)
            {
                writer.Write(entry.offset);
                writer.Write(entry.size);
                writer.Write(entry.type);
            }
            writer.Write(static_cast<uint32_t>(0));
            break;

        default:
            for (uint32_t value : record.opaque)
            {
                writer.Write(value);
            }
            break;
        }
    }

    if (!payload.empty())
    {
        writer.Write(reinterpret_cast<char*>(payload.data()), payload.size());
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterAaf(esfa::interface::Registry& registry)
{
    registry.RegisterReader("aaf", ParseAaf);
    registry.RegisterWriter("aaf", ExportAaf);
}

} // namespace gcesfa::formats
