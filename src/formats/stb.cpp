#include "gcesfa/formats/stb.hpp"

#include <any>
#include <cstdint>
#include <cstring>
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

using gcesfa::utils::WriteBytes;

constexpr uint32_t kTagJfvb = 0x4A465642u;
constexpr uint32_t kTagJctb = 0x4A435442u;

constexpr uint16_t kByteOrderMark = 0xFEFFu;

constexpr uint32_t kSeqParagraph = 0x80u;

constexpr uint32_t kParaFlag = 0x01u;
constexpr uint32_t kParaWait = 0x02u;
constexpr uint32_t kParaJump = 0x03u;
constexpr uint32_t kParaData = 0x80u;
constexpr uint32_t kParaDataId = 0x81u;
constexpr uint32_t kParaUnk82 = 0x82u;

constexpr uint32_t kOpVoid = 0x01u;
constexpr uint32_t kOpImmediate = 0x02u;
constexpr uint32_t kOpTime = 0x03u;
constexpr uint32_t kOpFvrName = 0x10u;
constexpr uint32_t kOpFvrIndex = 0x12u;
constexpr uint32_t kOpString = 0x18u;
constexpr uint32_t kOpIndex = 0x19u;

constexpr uint32_t kFvbParaEnd = 0x00u;
constexpr uint32_t kFvbParaData = 0x01u;
constexpr uint32_t kFvbParaReferName = 0x10u;
constexpr uint32_t kFvbParaReferIndex = 0x11u;
constexpr uint32_t kFvbParaRange = 0x12u;
constexpr uint32_t kFvbParaProgress = 0x13u;
constexpr uint32_t kFvbParaAdjust = 0x14u;
constexpr uint32_t kFvbParaOutside = 0x15u;
constexpr uint32_t kFvbParaInterpolate = 0x16u;

constexpr uint32_t kDataEntrySize[8] = { 0u, 1u, 2u, 4u, 8u, 16u, 32u, 64u };

size_t Align4(size_t value)
{
    return (value + 3u) & ~static_cast<size_t>(3u);
}

class StbSwapper
{
public:
    StbSwapper(uint8_t* data, size_t size)
        : mData(data)
        , mSize(size)
    {
    }

    void Run()
    {
        Require(mSize >= 0x20, "file shorter than header");
        Require(std::memcmp(mData, "STB", 4) == 0, "bad signature");
        Require(U16(0x04) == kByteOrderMark, "bad byte order mark");

        const uint16_t version = U16(0x06);
        Require(version >= 1 && version <= 3, "unsupported version");

        Require(U32(0x08) == static_cast<uint32_t>(mSize), "header size does not match file size");

        const uint32_t blockCount = U32(0x0C);

        Require(std::memcmp(mData + 0x10, "jstudio", 8) == 0, "bad target name");

        const uint16_t targetVersion = U16(0x1E);
        Require(targetVersion >= 2 && targetVersion <= 6, "unsupported target version");

        Reverse4(0x00);
        Swap16(0x04, 2);
        Swap32(0x08, 2);
        Swap16(0x18, 4);

        size_t pos = 0x20;
        for (uint32_t i = 0; i < blockCount; ++i) {
            pos = SwapBlock(pos);
        }

        Require(pos == mSize, "blocks do not tile to end of file");
    }

private:
    [[noreturn]] void Fail(const char* what) const
    {
        throw std::runtime_error(std::string("ParseStb: ") + what);
    }

    void Require(bool condition, const char* what) const
    {
        if (!condition) {
            Fail(what);
        }
    }

    uint16_t U16(size_t offset) const
    {
        Require(offset + 2 <= mSize, "read past end of file");
        return static_cast<uint16_t>((static_cast<uint16_t>(mData[offset]) << 8) | mData[offset + 1]);
    }

    uint32_t U32(size_t offset) const
    {
        Require(offset + 4 <= mSize, "read past end of file");
        return (static_cast<uint32_t>(mData[offset + 0]) << 24) |
               (static_cast<uint32_t>(mData[offset + 1]) << 16) |
               (static_cast<uint32_t>(mData[offset + 2]) << 8) |
                static_cast<uint32_t>(mData[offset + 3]);
    }

    void Reverse4(size_t offset)
    {
        Require(offset + 4 <= mSize, "swap past end of file");
        for (size_t i = 0; i < 2; ++i) {
            const uint8_t tmp = mData[offset + i];
            mData[offset + i] = mData[offset + 3 - i];
            mData[offset + 3 - i] = tmp;
        }
    }

    void Swap16(size_t offset, size_t count)
    {
        Require(offset + count * 2 <= mSize, "swap past end of file");
        for (size_t i = 0; i < count; ++i) {
            uint8_t* p = mData + offset + i * 2;
            const uint8_t tmp = p[0];
            p[0] = p[1];
            p[1] = tmp;
        }
    }

    void Swap32(size_t offset, size_t count)
    {
        Require(offset + count * 4 <= mSize, "swap past end of file");
        for (size_t i = 0; i < count; ++i) {
            Reverse4(offset + i * 4);
        }
    }

    size_t SwapBlock(size_t pos)
    {
        Require(pos + 8 <= mSize, "block header past end of file");

        const uint32_t blockSize = U32(pos);
        const uint32_t blockType = U32(pos + 4);

        Require(blockSize >= 8, "block too small");
        Require((blockSize % 4) == 0, "block size not a multiple of 4");
        Require(blockSize <= mSize - pos, "block past end of file");

        Swap32(pos, 2);

        if (blockType == kTagJfvb) {
            SwapFvb(pos + 8, blockSize - 8);
        } else if (blockType == kTagJctb) {
            SwapCtb(pos + 8, blockSize - 8);
        } else {
            const uint16_t idSize = U16(pos + 10);
            Swap16(pos + 8, 2);

            const size_t content = pos + 12 + Align4(idSize);
            Require(content <= pos + blockSize, "block identifier past end of block");

            SwapSequence(content, pos + blockSize);
        }

        return pos + blockSize;
    }

    void SwapSequence(size_t pos, size_t end)
    {
        while (pos < end) {
            Require(pos + 4 <= end, "sequence command past end of block");

            const uint32_t head = U32(pos);
            Swap32(pos, 1);

            const uint32_t type = head >> 24;
            const uint32_t param = head & 0x00FFFFFFu;

            if (type <= 0x7Fu) {
                pos += 4;
                continue;
            }

            Require(type == kSeqParagraph, "unknown sequence command");
            Require((param % 4) == 0, "paragraph payload not a multiple of 4");
            Require(param <= end - (pos + 4), "paragraph payload past end of block");

            SwapParagraphs(pos + 4, pos + 4 + param);
            pos += 4 + param;
        }

        Require(pos == end, "sequence does not tile to end of block");
    }

    void SwapParagraphs(size_t pos, size_t end)
    {
        while (pos < end) {
            Require(pos + 4 <= end, "paragraph header past end of payload");

            const uint16_t first = U16(pos);

            size_t size = 0;
            uint32_t type = 0;
            size_t content = 0;

            if ((first & 0x8000u) != 0) {
                Require(pos + 8 <= end, "paragraph header past end of payload");
                size = (static_cast<size_t>(first & 0x7FFFu) << 16) | U16(pos + 2);
                type = U32(pos + 4);
                Swap16(pos, 2);
                Swap32(pos + 4, 1);
                content = pos + 8;
            } else {
                size = first;
                type = U16(pos + 2);
                Swap16(pos, 2);
                content = pos + 4;
            }

            Require(size <= end - content, "paragraph payload past end of payload");
            Require(Align4(size) <= end - content, "paragraph payload past end of payload");
            const size_t next = content + Align4(size);

            if (type <= 0xFFu) {
                SwapReservedParagraph(type, content, size);
            } else {
                SwapObjectParagraph(type, content, size);
            }

            pos = next;
        }

        Require(pos == end, "paragraphs do not tile to end of payload");
    }

    void SwapReservedParagraph(uint32_t type, size_t content, size_t size)
    {
        switch (type) {
        case kParaFlag:
        case kParaWait:
        case kParaJump:
            Require(size == 4, "reserved paragraph payload is not 4 bytes");
            Swap32(content, 1);
            break;
        case kParaData:
            SwapDataChain(content, content + size);
            break;
        case kParaDataId: {
            Require(size >= 4, "data identifier paragraph too small");
            const uint16_t idSize = U16(content + 2);
            Swap16(content, 2);
            const size_t data = content + 4 + Align4(idSize);
            Require(data <= content + size, "data identifier past end of paragraph");
            Require(idSize == 4, "data identifier is not 4 bytes");
            Swap32(content + 4, 1);
            SwapDataChain(data, content + size);
            break;
        }
        case kParaUnk82:
            break;
        default:
            break;
        }
    }

    void SwapObjectParagraph(uint32_t type, size_t content, size_t size)
    {
        const uint32_t op = type & 0x1Fu;

        switch (op) {
        case kOpVoid:
            Require(size == 0, "void paragraph carries a payload");
            break;
        case kOpImmediate:
        case kOpTime:
        case kOpFvrIndex:
        case kOpIndex:
            Require(size != 0 && (size % 4) == 0, "value paragraph size is not a multiple of 4");
            Swap32(content, size / 4);
            break;
        case kOpFvrName:
        case kOpString:
            break;
        default:
            break;
        }
    }

    void SwapDataChain(size_t pos, size_t end)
    {
        while (pos < end) {
            const uint8_t status = mData[pos];
            if (status == 0) {
                return;
            }

            size_t cursor = pos + 1;
            size_t count = 1;
            if ((status & 0x08u) != 0) {
                Require(cursor < end, "data record count past end of paragraph");
                count = mData[cursor];
                cursor += 1;
            }

            const uint32_t entrySize = kDataEntrySize[status & 0x07u];
            if (entrySize == 0) {
                return;
            }

            Require(cursor + entrySize * count <= end, "data record past end of paragraph");

            if (entrySize == 2) {
                Swap16(cursor, count);
            } else if (entrySize == 4) {
                Swap32(cursor, count);
            } else if (entrySize != 1) {
                Fail("unsupported data record entry size");
            }

            pos = cursor + entrySize * count;
        }
    }

    void SwapFvb(size_t base, size_t size)
    {
        Require(size >= 0x10, "function value block shorter than header");
        Require(std::memcmp(mData + base, "FVB", 4) == 0, "bad function value signature");
        Require(U16(base + 4) == kByteOrderMark, "bad function value byte order mark");

        const uint16_t version = U16(base + 6);
        Require(version >= 2 && version <= 0x100, "unsupported function value version");

        Require(U32(base + 8) == static_cast<uint32_t>(size), "function value size mismatch");

        const uint32_t blockCount = U32(base + 0x0C);

        Swap16(base + 4, 2);
        Swap32(base + 8, 2);

        size_t pos = base + 0x10;
        for (uint32_t i = 0; i < blockCount; ++i) {
            Require(pos + 8 <= base + size, "function value block header past end");

            const uint32_t blockSize = U32(pos);
            const uint16_t blockType = U16(pos + 4);
            const uint16_t idSize = U16(pos + 6);

            Require(blockSize >= 8, "function value block too small");
            Require((blockSize % 4) == 0, "function value block size not a multiple of 4");
            Require(blockSize <= (base + size) - pos, "function value block past end");

            Swap32(pos, 1);
            Swap16(pos + 4, 2);

            const size_t content = pos + 8 + Align4(idSize);
            Require(content <= pos + blockSize, "function value identifier past end of block");

            SwapFvbParagraphs(content, pos + blockSize, blockType);
            pos += blockSize;
        }

        Require(pos == base + size, "function value blocks do not tile");
    }

    void SwapFvbParagraphs(size_t pos, size_t end, uint16_t blockType)
    {
        while (pos < end) {
            Require(pos + 4 <= end, "function value paragraph header past end");

            const uint16_t first = U16(pos);

            size_t size = 0;
            uint32_t type = 0;
            size_t content = 0;

            if ((first & 0x8000u) != 0) {
                Require(pos + 8 <= end, "function value paragraph header past end");
                size = (static_cast<size_t>(first & 0x7FFFu) << 16) | U16(pos + 2);
                type = U32(pos + 4);
                Swap16(pos, 2);
                Swap32(pos + 4, 1);
                content = pos + 8;
            } else {
                size = first;
                type = U16(pos + 2);
                Swap16(pos, 2);
                content = pos + 4;
            }

            Require(size <= end - content, "function value paragraph payload past end");
            Require(Align4(size) <= end - content, "function value paragraph payload past end");
            const size_t next = content + Align4(size);

            switch (type) {
            case kFvbParaEnd:
                Require(size == 0, "function value terminator carries a payload");
                break;
            case kFvbParaData:
                Require(size != 0 && (size % 4) == 0, "function value data size is not a multiple of 4");
                if (blockType == 1 || blockType == 3) {
                    Require(size == 8, "function value data size mismatch");
                } else if (blockType == 2) {
                    Require(size == 4, "function value data size mismatch");
                } else {
                    Require(size >= 8, "function value data size mismatch");
                }
                Swap32(content, size / 4);
                break;
            case kFvbParaReferName: {
                Require(size >= 4, "function value reference list too small");
                const uint32_t count = U32(content);
                Swap32(content, 1);
                size_t cursor = content + 4;
                for (uint32_t i = 0; i < count; ++i) {
                    Require(cursor + 4 <= content + size, "function value reference past end");
                    const uint32_t idSize = U32(cursor);
                    Swap32(cursor, 1);
                    cursor += 4;
                    Require(idSize <= (content + size) - cursor, "function value reference past end");
                    Require(Align4(idSize) <= (content + size) - cursor, "function value reference past end");
                    cursor += Align4(idSize);
                }
                Require(cursor == content + size, "function value references do not tile");
                break;
            }
            case kFvbParaReferIndex: {
                Require(size >= 4 && ((size - 4) % 4) == 0, "function value index list too small");
                const uint32_t count = U32(content);
                Require(count == (size - 4) / 4, "function value index list size mismatch");
                Swap32(content, static_cast<size_t>(count) + 1);
                break;
            }
            case kFvbParaRange:
                Require(size == 8, "function value range size mismatch");
                Swap32(content, 2);
                break;
            case kFvbParaProgress:
            case kFvbParaAdjust:
            case kFvbParaInterpolate:
                Require(size == 4, "function value attribute size mismatch");
                Swap32(content, 1);
                break;
            case kFvbParaOutside:
                Require(size == 4, "function value outside size mismatch");
                Swap16(content, 2);
                break;
            default:
                break;
            }

            pos = next;
        }

        Require(pos == end, "function value paragraphs do not tile");
    }

    void SwapCtb(size_t base, size_t size)
    {
        Require(size >= 0x10, "control block shorter than header");
        Require(std::memcmp(mData + base, "CTB", 4) == 0, "bad control signature");
        Require(U16(base + 4) == kByteOrderMark, "bad control byte order mark");
        Require(U16(base + 6) == 1, "unsupported control version");
        Require(U32(base + 8) == static_cast<uint32_t>(size), "control size mismatch");

        const uint32_t blockCount = U32(base + 0x0C);

        Reverse4(base);
        Swap16(base + 4, 2);
        Swap32(base + 8, 2);

        size_t pos = base + 0x10;
        for (uint32_t i = 0; i < blockCount; ++i) {
            Require(pos + 8 <= base + size, "control block header past end");

            const uint32_t blockSize = U32(pos);
            const uint16_t scheme = U16(pos + 4);
            const uint16_t idSize = U16(pos + 6);

            Require(blockSize >= 8, "control block too small");
            Require((blockSize % 4) == 0, "control block size not a multiple of 4");
            Require(blockSize <= (base + size) - pos, "control block past end");

            Swap32(pos, 1);
            Swap16(pos + 4, 2);

            const size_t content = pos + 8 + Align4(idSize);
            Require(content <= pos + blockSize, "control identifier past end of block");

            if (scheme == 1) {
                Require(content + 16 <= pos + blockSize, "control transform payload too small");
                Swap32(content, 4);
            }

            pos += blockSize;
        }

        Require(pos == base + size, "control blocks do not tile");
    }

    uint8_t* mData;
    size_t mSize;
};

std::shared_ptr<esfa::interface::ParsedAsset> ParseStb(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto stb = std::make_shared<gcesfa::formats::StbFile>();

    stb->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(stb->data.data()), static_cast<int32_t>(meta.size));
    }

    if (reader.GetEndianness() == esfa::bit::Endianness::Native) {
        return stb;
    }

    StbSwapper swapper(stb->data.data(), stb->data.size());
    swapper.Run();

    return stb;
}

void ExportStb(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto stb = std::static_pointer_cast<gcesfa::formats::StbFile>(asset);
    WriteBytes(writer, stb->data.data(), stb->data.size());
}

} // namespace

namespace gcesfa::formats {

void RegisterStb(esfa::interface::Registry& registry)
{
    registry.RegisterReader("stb", ParseStb);
    registry.RegisterWriter("stb", ExportStb);
}

} // namespace gcesfa::formats
