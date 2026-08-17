// test/test_bti.cpp
//
// Verifies BTI endian conversion
// The resulting LE file must:
//  1. Have the same size/layout as the BE file.
//  2. Preserve all semantic BtiImage values.
//  3. Byte-swap endian-sensitive integer fields.
//  4. Preserve opaque image/padding bytes.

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

#include "gcesfa/formats/bti.hpp"
#include "gcesfa/gcesfa.hpp"

namespace {

constexpr std::uint32_t kDataOffset = 0x28;
constexpr std::uint32_t kPaletteOffset = 0x4D;

constexpr std::size_t kImageDataSize = 32;
constexpr std::size_t kPaletteDataSize = 3;
constexpr std::size_t kTotalFileSize = 83;

constexpr std::size_t kImagePaddingOffset = 0x20;
constexpr std::size_t kImagePaddingSize = 8;

constexpr std::size_t kPalettePaddingOffset = 0x48;
constexpr std::size_t kPalettePaddingSize = 5;

// Big-endian BTI:
//
//   0x00  image format        = 0x09 (C8)
//   0x01  alpha enabled       = 0x01
//   0x02  width               = 0x0008
//   0x04  height              = 0x0004
//   0x08  palette enabled     = 0x01
//   0x09  palette format      = 0x02
//   0x0A  palette entries     = 0x0003
//   0x0C  palette offset      = 0x0000004D
//   0x14  min filter          = 0x01
//   0x15  mag filter          = 0x00
//   0x16  min LOD             = -8
//   0x17  max LOD             = 24
//   0x18  image count         = 0x01
//   0x1A  LOD bias            = -256
//   0x1C  image data offset   = 0x00000028

const std::uint8_t kTestBtiBytes[kTotalFileSize] = {
    // Header: 0x00 - 0x1F
    0x09, 0x01, 0x00, 0x08, 0x00, 0x04, 0x01, 0x02,
    0x01, 0x02, 0x00, 0x03, 0x00, 0x00, 0x00, 0x4D,
    0x01, 0x00, 0x01, 0x02, 0x01, 0x00, 0xF8, 0x18,
    0x01, 0x7A, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x28,

    // Padding: 0x20 - 0x27
    0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8,

    // Image data: 0x28 - 0x47
    0x03, 0x08, 0x0D, 0x12, 0x17, 0x1C, 0x21, 0x26,
    0x2B, 0x30, 0x35, 0x3A, 0x3F, 0x44, 0x49, 0x4E,
    0x53, 0x58, 0x5D, 0x62, 0x67, 0x6C, 0x71, 0x76,
    0x7B, 0x80, 0x85, 0x8A, 0x8F, 0x94, 0x99, 0x9E,

    // Padding: 0x48 - 0x4C
    0xB1, 0xB2, 0xB3, 0xB4, 0xB5,

    // Palette: 0x4D - 0x52
    // 0x1234, 0x5678, 0x9ABC in BE
    0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC
};

void WriteTestFile(const std::filesystem::path& path, std::uint8_t imageFormat = 0x09)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);

    if (!out.is_open())
    {
        throw std::runtime_error(
            "test setup: failed to create '" + path.string() + "'");
    }

    out.put(static_cast<char>(imageFormat));
    out.write(
        reinterpret_cast<const char*>(kTestBtiBytes + 1),
        kTotalFileSize - 1);

    if (!out)
    {
        throw std::runtime_error(
            "test setup: failed to write '" + path.string() + "'");
    }
}

std::vector<std::uint8_t> ReadFile(const std::filesystem::path& path)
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
    const std::vector<std::uint8_t>& be,
    const std::vector<std::uint8_t>& le,
    std::size_t offset)
{
    assert(le[offset + 0] == be[offset + 1]);
    assert(le[offset + 1] == be[offset + 0]);
}

void Assert32Swapped(
    const std::vector<std::uint8_t>& be,
    const std::vector<std::uint8_t>& le,
    std::size_t offset)
{
    assert(le[offset + 0] == be[offset + 3]);
    assert(le[offset + 1] == be[offset + 2]);
    assert(le[offset + 2] == be[offset + 1]);
    assert(le[offset + 3] == be[offset + 0]);
}

void AssertBytesUnchanged(
    const std::vector<std::uint8_t>& be,
    const std::vector<std::uint8_t>& le,
    std::size_t offset,
    std::size_t size)
{
    for (std::size_t i = 0; i < size; ++i)
    {
        assert(le[offset + i] == be[offset + i]);
    }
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
        "esfa_bti_gap_test.bti";

    const std::filesystem::path roundtripFile =
        std::filesystem::temp_directory_path() /
        "esfa_bti_gap_roundtrip.bti";

    try
    {
        WriteTestFile(testFile);

        esfa::interface::Registry registry;
        gcesfa::RegisterDefaultFormats(registry);

        esfa::interface::AssetMeta meta;
        meta.name = "test_gap_texture";
        meta.offset = 0;
        meta.size = kTotalFileSize;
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
            registry.Parse("bti", reader, meta, ctx);

        auto beBti =
            std::static_pointer_cast<gcesfa::formats::BtiImage>(parsed);

        assert(beBti->imageFormat == 0x09);
        assert(beBti->alphaEnabled == 0x01);
        assert(beBti->width == 8);
        assert(beBti->height == 4);
        assert(beBti->wrapS == 0x01);
        assert(beBti->wrapT == 0x02);
        assert(beBti->paletteEnabled == 0x01);
        assert(beBti->paletteFormat == 0x02);
        assert(beBti->mipmapEnabled == 0x01);
        assert(beBti->edgeLODEnabled == 0x00);
        assert(beBti->biasClampEnabled == 0x01);
        assert(beBti->maxAnisotropy == 0x02);
        assert(beBti->minFilter == 0x01);
        assert(beBti->magFilter == 0x00);
        assert(beBti->minLOD == -8);
        assert(beBti->maxLOD == 24);
        assert(beBti->imageCount == 1);
        assert(beBti->unknown == 0x7A);
        assert(beBti->lodBias == -256);

        assert(beBti->dataOffset == kDataOffset);
        assert(beBti->paletteOffset == kPaletteOffset);
        assert(beBti->paletteNumEntries == 3);

        assert(beBti->imageData.size() == kImageDataSize);

        for (std::size_t i = 0; i < kImageDataSize; ++i)
        {
            assert(
                beBti->imageData[i] ==
                static_cast<std::uint8_t>(i * 5 + 3));
        }

        assert(beBti->paletteData.size() == kPaletteDataSize);

        // Palette:
        //
        // 0x1234
        // 0x5678
        // 0x9ABC
        //
        // stored as BE bytes.

        assert(beBti->paletteData[0] == 0x1234);
        assert(beBti->paletteData[1] == 0x5678);
        assert(beBti->paletteData[2] == 0x9ABC);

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

        registry.Export("bti", writer, beBti, ctx);
        writer.Close();

        assert(
            std::filesystem::file_size(roundtripFile) ==
            kTotalFileSize);

        const auto beBytes = ReadFile(testFile);
        const auto leBytes = ReadFile(roundtripFile);

        assert(beBytes.size() == kTotalFileSize);
        assert(leBytes.size() == kTotalFileSize);

        // Single-byte fields are never endian-swapped.
        AssertBytesUnchanged(beBytes, leBytes, 0x00, 0x02);

        // width: 0x0008 -> 0x0800 on disk
        Assert16Swapped(beBytes, leBytes, 0x02);

        // height: 0x0004 -> 0x0400 on disk
        Assert16Swapped(beBytes, leBytes, 0x04);

        // palette entry count: 0x0003 -> 0x0300 on disk
        Assert16Swapped(beBytes, leBytes, 0x0A);

        // palette offset: 0x0000004D -> 0x4D000000 on disk
        Assert32Swapped(beBytes, leBytes, 0x0C);

        AssertBytesUnchanged(beBytes, leBytes, 0x10, 0x0A);

        // LOD bias: -256 -> 0x00FF on little-endian disk.
        Assert16Swapped(beBytes, leBytes, 0x1A);

        // image data offset: 0x00000028 -> 0x28000000 on disk
        Assert32Swapped(beBytes, leBytes, 0x1C);

        // Wrap and palette fields are individual bytes.
        AssertBytesUnchanged(
            beBytes,
            leBytes,
            0x06,
            0x04);

        // Padding must remain in the same locations.
        AssertBytesUnchanged(
            beBytes,
            leBytes,
            kImagePaddingOffset,
            kImagePaddingSize);

        AssertBytesUnchanged(
            beBytes,
            leBytes,
            kPalettePaddingOffset,
            kPalettePaddingSize);

        // Image data is opaque byte data and must NOT be endian-swapped.
        AssertBytesUnchanged(
            beBytes,
            leBytes,
            kDataOffset,
            kImageDataSize);

        // Palette entries are 16-bit values and therefore ARE endian-swapped.
        Assert16Swapped(beBytes, leBytes, kPaletteOffset + 0);
        Assert16Swapped(beBytes, leBytes, kPaletteOffset + 2);
        Assert16Swapped(beBytes, leBytes, kPaletteOffset + 4);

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
        reparsedReader.SetEndianness(
            esfa::bit::Endianness::Little);

        auto reparsed =
            registry.Parse(
                "bti",
                reparsedReader,
                meta,
                ctx);

        auto leBti =
            std::static_pointer_cast<gcesfa::formats::BtiImage>(
                reparsed);

        assert(leBti->imageFormat == beBti->imageFormat);
        assert(leBti->alphaEnabled == beBti->alphaEnabled);
        assert(leBti->width == beBti->width);
        assert(leBti->height == beBti->height);
        assert(leBti->wrapS == beBti->wrapS);
        assert(leBti->wrapT == beBti->wrapT);
        assert(leBti->paletteEnabled == beBti->paletteEnabled);
        assert(leBti->paletteFormat == beBti->paletteFormat);
        assert(leBti->mipmapEnabled == beBti->mipmapEnabled);
        assert(leBti->edgeLODEnabled == beBti->edgeLODEnabled);
        assert(leBti->biasClampEnabled == beBti->biasClampEnabled);
        assert(leBti->maxAnisotropy == beBti->maxAnisotropy);
        assert(leBti->minFilter == beBti->minFilter);
        assert(leBti->magFilter == beBti->magFilter);
        assert(leBti->minLOD == beBti->minLOD);
        assert(leBti->maxLOD == beBti->maxLOD);
        assert(leBti->imageCount == beBti->imageCount);
        assert(leBti->unknown == beBti->unknown);
        assert(leBti->lodBias == beBti->lodBias);

        assert(leBti->dataOffset == beBti->dataOffset);
        assert(leBti->paletteOffset == beBti->paletteOffset);
        assert(leBti->paletteNumEntries == beBti->paletteNumEntries);

        assert(leBti->imageData == beBti->imageData);
        assert(leBti->paletteData == beBti->paletteData);

        fileStream->Close();
        outFileStream->Close();
        reparsedFileStream->Close();

        WriteTestFile(testFile, 0x0F);
        auto unsupportedFileStream =
            std::make_shared<esfa::stream::FileStream>(
                testFile,
                esfa::stream::FileMode::Read);
        auto unsupportedBounded =
            std::make_shared<esfa::stream::BoundedStream>(
                unsupportedFileStream,
                0,
                meta.size);
        esfa::binary::Reader unsupportedReader(unsupportedBounded);
        unsupportedReader.SetEndianness(esfa::bit::Endianness::Big);

        bool unsupportedFormatRejected = false;
        try
        {
            (void)registry.Parse("bti", unsupportedReader, meta, ctx);
        }
        catch (const std::runtime_error& error)
        {
            unsupportedFormatRejected =
                std::string(error.what()) ==
                "ParseBti: unknown or unsupported image format 15";
        }
        unsupportedFileStream->Close();
        assert(unsupportedFormatRejected);

        assert(RemoveTestFiles(testFile, roundtripFile));

        std::cout << "test_bti: all assertions passed\n";
        return 0;
    }
    catch (...)
    {
        (void)RemoveTestFiles(testFile, roundtripFile);
        throw;
    }
}
