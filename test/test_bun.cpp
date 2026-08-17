// test/test_bun.cpp
//
// Verifies BUN bundle archive parse/export round-trip.
// The resulting LE file must:
//  1. Have the same size/layout as the BE file.
//  2. Preserve all BunArchive field values.
//  3. Keep non-BTI item data bytes unchanged.
//  4. Byte-swap the BTI header in any item with type == 1.

#include <any>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/bounded_stream.hpp"
#include "esfa/processing/stream/file_stream.hpp"

#include "gcesfa/formats/bun.hpp"
#include "gcesfa/gcesfa.hpp"

namespace {

void WriteU32BE(std::vector<uint8_t>& buf, uint32_t v)
{
    buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >>  8) & 0xFF));
    buf.push_back(static_cast<uint8_t>( v        & 0xFF));
}

void WriteBytes(std::vector<uint8_t>& buf, const uint8_t* data, std::size_t size)
{
    buf.insert(buf.end(), data, data + size);
}

// Three items:
//   Item 0  type=0  "sound"  3 raw bytes
//   Item 1  type=1  "tex"    32-byte BTI header (triggers swap)
//   Item 2  type=2  ""       empty name and data
//
// Wire format (big-endian):
//   u32 fileCount
//   per item: u32 type, u32 size, u32 nameLen, char[nameLen], u8[size]

constexpr const char kName0[] = "sound";
constexpr uint32_t   kType0   = 0;
const uint8_t kData0[]        = { 0xAA, 0xBB, 0xCC };

constexpr const char kName1[] = "tex";
constexpr uint32_t   kType1   = 1;

// 32-byte BTI header, big-endian on disk.
//
// Swapped fields (from bun.cpp SwapBtiHeaderData):
//   +0x02  u16  width
//   +0x04  u16  height
//   +0x0A  u16  paletteNumEntries
//   +0x0C  u32  paletteOffset
//   +0x1A  s16  lodBias
//   +0x1C  u32  dataOffset
const uint8_t kBtiHeader[32] = {
    // +00  imageFormat (u8)
    0x09,
    // +01  alphaEnabled (u8)
    0x01,
    // +02  width  = 0x0040
    0x00, 0x40,
    // +04  height = 0x0020
    0x00, 0x20,
    // +06  wrap modes
    0x01, 0x02,
    // +08  palette enabled and format
    0x01, 0x02,
    // +0A  paletteNumEntries = 0x0004
    0x00, 0x04,
    // +0C  paletteOffset = 0x00000060
    0x00, 0x00, 0x00, 0x60,
    // +10  mipmap, edge LOD, bias clamp, max anisotropy
    0x01, 0x00, 0x01, 0x02,
    // +14  min filter and mag filter
    0x01, 0x00,
    // +16  min LOD and max LOD
    0xF8, 0x18,
    // +18  image count and unknown byte
    0x01, 0x7A,
    // +1A  lodBias = -256
    0xFF, 0x00,
    // +1C  dataOffset = 0x00000080
    0x00, 0x00, 0x00, 0x80,
};

constexpr uint32_t kType2 = 2;

std::vector<uint8_t> BuildTestBunBytes()
{
    std::vector<uint8_t> buf;

    WriteU32BE(buf, 3);

    WriteU32BE(buf, kType0);
    WriteU32BE(buf, static_cast<uint32_t>(sizeof(kData0)));
    WriteU32BE(buf, static_cast<uint32_t>(sizeof(kName0) - 1));
    WriteBytes(buf, reinterpret_cast<const uint8_t*>(kName0), sizeof(kName0) - 1);
    WriteBytes(buf, kData0, sizeof(kData0));

    WriteU32BE(buf, kType1);
    WriteU32BE(buf, static_cast<uint32_t>(sizeof(kBtiHeader)));
    WriteU32BE(buf, static_cast<uint32_t>(sizeof(kName1) - 1));
    WriteBytes(buf, reinterpret_cast<const uint8_t*>(kName1), sizeof(kName1) - 1);
    WriteBytes(buf, kBtiHeader, sizeof(kBtiHeader));

    WriteU32BE(buf, kType2);
    WriteU32BE(buf, 0);
    WriteU32BE(buf, 0);

    return buf;
}

void WriteTestFile(const std::filesystem::path& path,
                   const std::vector<uint8_t>& bytes)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);

    if (!out.is_open())
    {
        throw std::runtime_error(
            "test setup: failed to create '" + path.string() + "'");
    }

    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));

    if (!out)
    {
        throw std::runtime_error(
            "test setup: failed to write '" + path.string() + "'");
    }
}

std::vector<uint8_t> ReadFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);

    if (!in.is_open())
    {
        throw std::runtime_error(
            "test: failed to open '" + path.string() + "'");
    }

    return {
        std::istreambuf_iterator<char>(in),
        std::istreambuf_iterator<char>()
    };
}

void Assert16Swapped(
    const std::vector<uint8_t>& be,
    const std::vector<uint8_t>& le,
    std::size_t offset)
{
    assert(le[offset + 0] == be[offset + 1]);
    assert(le[offset + 1] == be[offset + 0]);
}

void Assert32Swapped(
    const std::vector<uint8_t>& be,
    const std::vector<uint8_t>& le,
    std::size_t offset)
{
    assert(le[offset + 0] == be[offset + 3]);
    assert(le[offset + 1] == be[offset + 2]);
    assert(le[offset + 2] == be[offset + 1]);
    assert(le[offset + 3] == be[offset + 0]);
}

void AssertBytesUnchanged(
    const std::vector<uint8_t>& be,
    const std::vector<uint8_t>& le,
    std::size_t offset,
    std::size_t size)
{
    for (std::size_t i = 0; i < size; ++i)
    {
        assert(le[offset + i] == be[offset + i]);
    }
}

void AssertBunEqual(
    const gcesfa::formats::BunArchive& a,
    const gcesfa::formats::BunArchive& b)
{
    assert(a.items.size() == b.items.size());
    for (std::size_t i = 0; i < a.items.size(); ++i)
    {
        assert(a.items[i].type == b.items[i].type);
        assert(a.items[i].size == b.items[i].size);
        assert(a.items[i].name == b.items[i].name);
        assert(a.items[i].data == b.items[i].data);
    }
}

std::size_t Item0DataOffset()
{
    // fileCount(4) + type(4) + size(4) + nameLen(4) + "sound"(5)
    return 4 + 4 + 4 + 4 + (sizeof(kName0) - 1);
}

std::size_t Item1DataOffset()
{
    return Item0DataOffset()
        + sizeof(kData0)
        + 4 + 4 + 4
        + (sizeof(kName1) - 1);
}

bool RemoveTestFiles(
    const std::filesystem::path& testFile,
    const std::filesystem::path& roundtripFile)
{
    std::error_code error;
    std::filesystem::remove(testFile, error);
    bool cleanupSucceeded = !error;
    error.clear();
    const bool testExists = std::filesystem::exists(testFile, error);
    cleanupSucceeded = cleanupSucceeded && !error && !testExists;
    error.clear();
    std::filesystem::remove(roundtripFile, error);
    cleanupSucceeded = cleanupSucceeded && !error;
    error.clear();
    const bool roundtripExists = std::filesystem::exists(roundtripFile, error);
    return cleanupSucceeded && !error && !roundtripExists;
}

} // namespace

int main()
{
    const std::filesystem::path testFile =
        std::filesystem::temp_directory_path() /
        "esfa_bun_gap_test.bun";

    const std::filesystem::path roundtripFile =
        std::filesystem::temp_directory_path() /
        "esfa_bun_gap_roundtrip.bun";

    try
    {
        const auto beBytes = BuildTestBunBytes();
        WriteTestFile(testFile, beBytes);

        const std::size_t kTotalFileSize = beBytes.size();

        esfa::interface::Registry registry;
        gcesfa::RegisterDefaultFormats(registry);
        gcesfa::formats::RegisterBun(registry);

        esfa::interface::AssetMeta meta;
        meta.name       = "test_bun_archive";
        meta.offset     = 0;
        meta.size       = static_cast<uint32_t>(kTotalFileSize);
        meta.sourceFile = testFile;

        auto fileStream =
            std::make_shared<esfa::stream::FileStream>(
                testFile,
                esfa::stream::FileMode::Read);

        auto bounded =
            std::make_shared<esfa::stream::BoundedStream>(
                fileStream,
                meta.offset,
                meta.size);

        esfa::binary::Reader reader(bounded);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        std::any ctx;

        auto parsed =
            registry.Parse("bun", reader, meta, ctx);

        auto archive =
            std::static_pointer_cast<gcesfa::formats::BunArchive>(parsed);

        assert(archive->items.size() == 3);

        assert(archive->items[0].type == kType0);
        assert(archive->items[0].name == std::string(kName0));
        assert(archive->items[0].size == sizeof(kData0));
        assert(archive->items[0].data.size() == sizeof(kData0));
        assert(archive->items[0].data[0] == kData0[0]);
        assert(archive->items[0].data[1] == kData0[1]);
        assert(archive->items[0].data[2] == kData0[2]);

        assert(archive->items[1].type == kType1);
        assert(archive->items[1].name == std::string(kName1));
        assert(archive->items[1].size == sizeof(kBtiHeader));
        assert(archive->items[1].data.size() == sizeof(kBtiHeader));

        assert(archive->items[2].type == kType2);
        assert(archive->items[2].name.empty());
        assert(archive->items[2].size == 0);
        assert(archive->items[2].data.empty());

        auto outFileStream =
            std::make_shared<esfa::stream::FileStream>(
                roundtripFile,
                esfa::stream::FileMode::Write);

        auto outBounded =
            std::make_shared<esfa::stream::BoundedStream>(
                outFileStream,
                0,
                meta.size);

        esfa::binary::Writer writer(outBounded);
        writer.SetEndianness(esfa::bit::Endianness::Little);

        registry.Export("bun", writer, archive, ctx);
        writer.Close();

        assert(std::filesystem::file_size(roundtripFile) == kTotalFileSize);

        const auto beFile = ReadFile(testFile);
        const auto leFile = ReadFile(roundtripFile);

        assert(beFile.size() == kTotalFileSize);
        assert(leFile.size() == kTotalFileSize);

        // --- fileCount ---
        Assert32Swapped(beFile, leFile, 0);

        // --- item 0: type/size/nameLen header fields + raw data preserved ---
        const std::size_t item0HeaderOff = 4; // right after fileCount
        Assert32Swapped(beFile, leFile, item0HeaderOff + 0x00); // type
        Assert32Swapped(beFile, leFile, item0HeaderOff + 0x04); // size
        Assert32Swapped(beFile, leFile, item0HeaderOff + 0x08); // nameLen
        AssertBytesUnchanged(beFile, leFile, item0HeaderOff + 0x0C, sizeof(kName0) - 1); // name

        const std::size_t item0DataOff = Item0DataOffset();
        AssertBytesUnchanged(beFile, leFile, item0DataOff, sizeof(kData0));

        // --- item 1: BTI header swap ---
        const std::size_t item1HeaderOff = item0DataOff + sizeof(kData0);
        Assert32Swapped(beFile, leFile, item1HeaderOff + 0x00); // type
        Assert32Swapped(beFile, leFile, item1HeaderOff + 0x04); // size
        Assert32Swapped(beFile, leFile, item1HeaderOff + 0x08); // nameLen
        AssertBytesUnchanged(beFile, leFile, item1HeaderOff + 0x0C, sizeof(kName1) - 1); // name

        const std::size_t btiOff = Item1DataOffset();

        // single-byte fields are unchanged
        assert(leFile[btiOff + 0x00] == beFile[btiOff + 0x00]);
        assert(leFile[btiOff + 0x01] == beFile[btiOff + 0x01]);

        // width
        Assert16Swapped(beFile, leFile, btiOff + 0x02);

        // height
        Assert16Swapped(beFile, leFile, btiOff + 0x04);

        // Wrap and palette fields are individual bytes.
        AssertBytesUnchanged(beFile, leFile, btiOff + 0x06, 4);

        // paletteNumEntries
        Assert16Swapped(beFile, leFile, btiOff + 0x0A);

        // paletteOffset
        Assert32Swapped(beFile, leFile, btiOff + 0x0C);

        // Texture state and LOD byte fields are unchanged.
        AssertBytesUnchanged(beFile, leFile, btiOff + 0x10, 10);

        // LOD bias
        Assert16Swapped(beFile, leFile, btiOff + 0x1A);

        // dataOffset
        Assert32Swapped(beFile, leFile, btiOff + 0x1C);

        // item 2: empty item, header fields only
        const std::size_t item2HeaderOff = btiOff + sizeof(kBtiHeader);
        Assert32Swapped(beFile, leFile, item2HeaderOff + 0x00); // type
        Assert32Swapped(beFile, leFile, item2HeaderOff + 0x04); // size
        Assert32Swapped(beFile, leFile, item2HeaderOff + 0x08); // nameLen
        assert(item2HeaderOff + 0x0C == kTotalFileSize); // no name, no data, ends the file

        auto reparsedFileStream =
            std::make_shared<esfa::stream::FileStream>(
                roundtripFile,
                esfa::stream::FileMode::Read);

        auto reparsedBounded =
            std::make_shared<esfa::stream::BoundedStream>(
                reparsedFileStream,
                0,
                meta.size);

        esfa::binary::Reader reparsedReader(reparsedBounded);
        reparsedReader.SetEndianness(esfa::bit::Endianness::Little);

        auto reparsed = registry.Parse("bun", reparsedReader, meta, ctx);
        auto leArchive =
            std::static_pointer_cast<gcesfa::formats::BunArchive>(reparsed);
        AssertBunEqual(*archive, *leArchive);

        fileStream->Close();
        outFileStream->Close();
        reparsedFileStream->Close();

        assert(RemoveTestFiles(testFile, roundtripFile));

        std::cout << "test_bun: all assertions passed\n";
        return 0;
    }
    catch (...)
    {
        (void)RemoveTestFiles(testFile, roundtripFile);
        throw;
    }
}
