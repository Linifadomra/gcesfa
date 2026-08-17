// test/test_pdt.cpp
//
// Verifies PDT (MSM_STREAM_HEADER) endian conversion, for both the
// streamMax == 0 (no stream data) short-circuit and the fully populated
// streamPackList / adpcmParams / streamPacks path.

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
#include <system_error>
#include <vector>

#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/bounded_stream.hpp"
#include "esfa/processing/stream/file_stream.hpp"

#include "gcesfa/formats/pdt.hpp"
#include "gcesfa/gcesfa.hpp"

namespace {

using gcesfa::formats::PdtContainer;

constexpr std::size_t kHeaderSize = 0x20;

class BeBuilder
{
public:
    void I16(std::int16_t v) { U16(static_cast<std::uint16_t>(v)); }

    void U16(std::uint16_t v)
    {
        bytes_.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
        bytes_.push_back(static_cast<std::uint8_t>(v & 0xFF));
    }

    void I32(std::int32_t v) { U32(static_cast<std::uint32_t>(v)); }

    void U32(std::uint32_t v)
    {
        bytes_.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFF));
        bytes_.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFF));
        bytes_.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
        bytes_.push_back(static_cast<std::uint8_t>(v & 0xFF));
    }

    void U8(std::uint8_t v) { bytes_.push_back(v); }

    void Fill(std::size_t count, std::uint8_t base)
    {
        for (std::size_t i = 0; i < count; ++i)
        {
            bytes_.push_back(static_cast<std::uint8_t>(base + i));
        }
    }

    std::size_t size() const { return bytes_.size(); }
    const std::vector<std::uint8_t>& data() const { return bytes_; }

private:
    std::vector<std::uint8_t> bytes_;
};

void WriteTestFile(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open())
    {
        throw std::runtime_error("test setup: failed to create '" + path.string() + "'");
    }
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

std::vector<std::uint8_t> ReadFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open())
    {
        throw std::runtime_error("test: failed to open '" + path.string() + "'");
    }
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void Assert16Swapped(const std::vector<std::uint8_t>& be, const std::vector<std::uint8_t>& le, std::size_t o)
{
    assert(le[o + 0] == be[o + 1]);
    assert(le[o + 1] == be[o + 0]);
}

void Assert32Swapped(const std::vector<std::uint8_t>& be, const std::vector<std::uint8_t>& le, std::size_t o)
{
    assert(le[o + 0] == be[o + 3]);
    assert(le[o + 1] == be[o + 2]);
    assert(le[o + 2] == be[o + 1]);
    assert(le[o + 3] == be[o + 0]);
}

void AssertByteUnchanged(const std::vector<std::uint8_t>& be, const std::vector<std::uint8_t>& le, std::size_t o)
{
    assert(le[o] == be[o]);
}

std::shared_ptr<PdtContainer> RoundTrip(
    esfa::interface::Registry& registry,
    const std::filesystem::path& srcPath,
    const std::filesystem::path& dstPath,
    std::size_t fileSize)
{
    esfa::interface::AssetMeta meta;
    meta.name = "pdt";
    meta.offset = 0;
    meta.size = fileSize;
    meta.sourceFile = srcPath;

    auto fileStream = std::make_shared<esfa::stream::FileStream>(
        srcPath, esfa::stream::FileMode::Read);
    auto bounded = std::make_shared<esfa::stream::BoundedStream>(
        fileStream, meta.offset, meta.size);

    esfa::binary::Reader reader(bounded);
    reader.SetEndianness(esfa::bit::Endianness::Big);

    std::any ctx;
    auto parsed = registry.Parse("pdt", reader, meta, ctx);
    auto pdt = std::static_pointer_cast<PdtContainer>(parsed);

    auto outFileStream = std::make_shared<esfa::stream::FileStream>(
        dstPath, esfa::stream::FileMode::Write);
    auto outBounded = std::make_shared<esfa::stream::BoundedStream>(
        outFileStream, 0, meta.size);

    esfa::binary::Writer writer(outBounded);
    writer.SetEndianness(esfa::bit::Endianness::Little);

    registry.Export("pdt", writer, pdt, ctx);
    writer.Close();

    return pdt;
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

// Case 1: streamMax == 0. ParsePdt/ExportPdt short-circuit straight to raw sampleData starting at kHeaderSize
std::vector<std::uint8_t> BuildEmptyStreamsBytes()
{
    BeBuilder b;
    b.I16(1);  // version
    b.I16(0);  // streamMax == 0 -> no stream data at all
    b.I32(0);  // chanMax
    b.I32(0);  // sampleFrq
    b.I32(0);  // maxBufs
    b.U32(0);  // streamPackListOfs (unused when streamMax == 0)
    b.U32(0);  // adpcmParamOfs
    b.U32(0);  // streamPackOfs
    b.U32(0);  // sampleOfs
    b.Fill(12, 0x50); // raw sample bytes immediately after the header
    return b.data();
}

void TestEmptyStreams(esfa::interface::Registry& registry)
{
    const auto testFile = std::filesystem::temp_directory_path() / "esfa_pdt_empty_test.pdt";
    const auto roundtripFile = std::filesystem::temp_directory_path() / "esfa_pdt_empty_roundtrip.pdt";

    try
    {
        const auto beBytes = BuildEmptyStreamsBytes();
        WriteTestFile(testFile, beBytes);

        auto pdt = RoundTrip(registry, testFile, roundtripFile, beBytes.size());

        assert(pdt->header.version == 1);
        assert(pdt->header.streamMax == 0);
        assert(pdt->streamPackList.empty());
        assert(pdt->adpcmParams.empty());
        assert(pdt->streamPacks.empty());
        assert(pdt->sampleData.size() == beBytes.size() - kHeaderSize);

        const auto leBytes = ReadFile(roundtripFile);
        assert(leBytes.size() == beBytes.size());

        Assert16Swapped(beBytes, leBytes, 0x00); // version
        Assert16Swapped(beBytes, leBytes, 0x02); // streamMax
        Assert32Swapped(beBytes, leBytes, 0x04); // chanMax
        Assert32Swapped(beBytes, leBytes, 0x08); // sampleFrq
        Assert32Swapped(beBytes, leBytes, 0x0C); // maxBufs
        Assert32Swapped(beBytes, leBytes, 0x10); // streamPackListOfs
        Assert32Swapped(beBytes, leBytes, 0x14); // adpcmParamOfs
        Assert32Swapped(beBytes, leBytes, 0x18); // streamPackOfs
        Assert32Swapped(beBytes, leBytes, 0x1C); // sampleOfs

        for (std::size_t i = kHeaderSize; i < beBytes.size(); ++i)
        {
            AssertByteUnchanged(beBytes, leBytes, i); // sample data: raw, never swapped
        }

        assert(RemoveTestFiles(testFile, roundtripFile));
        std::cout << "TestEmptyStreams: passed\n";
    }
    catch (...)
    {
        (void)RemoveTestFiles(testFile, roundtripFile);
        throw;
    }
}

// Case 2: streamMax > 0:
//   streamPackList (u32[streamMax]) -> adpcmParams (SND_ADPCMSTREAM_INFO[])
//   -> streamPacks (MSM_STREAM_PACK[]) -> raw sampleData.
//
// Layout (BE on disk):
//   0x00              header (0x20)
//   0x20              streamPackList: 2x u32                       (0x08)
//   0x28              adpcmParams: 2x SND_ADPCMSTREAM_INFO (0x20)   (0x40)
//   0x68              streamPacks: 1x MSM_STREAM_PACK (0x20)        (0x20)
//   0x88              sampleData: 8 raw bytes                      (0x08)
//   0x90              EOF

constexpr std::size_t kPopHeaderOfs        = 0x00;
constexpr std::size_t kPopStreamListOfs    = 0x20;
constexpr std::size_t kPopAdpcmOfs         = 0x28;
constexpr std::size_t kPopStreamPackOfs    = 0x68;
constexpr std::size_t kPopSampleOfs        = 0x88;
constexpr std::size_t kPopSampleDataSize   = 0x08;
constexpr std::size_t kPopTotalSize        = kPopSampleOfs + kPopSampleDataSize;

std::vector<std::uint8_t> BuildPopulatedStreamsBytes()
{
    BeBuilder b;

    // Header
    b.I16(1);                              // version
    b.I16(2);                              // streamMax (drives streamPackList count)
    b.I32(2);                              // chanMax
    b.I32(32000);                          // sampleFrq
    b.I32(4);                              // maxBufs
    b.U32(static_cast<uint32_t>(kPopStreamListOfs));
    b.U32(static_cast<uint32_t>(kPopAdpcmOfs));
    b.U32(static_cast<uint32_t>(kPopStreamPackOfs));
    b.U32(static_cast<uint32_t>(kPopSampleOfs));
    assert(b.size() == kHeaderSize);

    // streamPackList: absolute file offsets; zero marks an unused stream ID.
    b.U32(static_cast<uint32_t>(kPopStreamPackOfs));
    b.U32(0);
    assert(b.size() == kPopAdpcmOfs);

    // adpcmParams: 2x SND_ADPCMSTREAM_INFO (16x int16 coef table)
    for (int record = 0; record < 2; ++record)
    {
        for (int i = 0; i < 16; ++i)
        {
            b.I16(static_cast<int16_t>(0x0100 + record * 0x0100 + i));
        }
    }
    assert(b.size() == kPopStreamPackOfs);

    // streamPacks: 1x MSM_STREAM_PACK
    b.U8(0x03); // flag (loop | stereo)
    b.U8(0x40); // vol
    b.U8(0x00); // pan
    b.U8(0x00); // span
    b.U8(0x01); // auxA
    b.U8(0x00); // auxB
    b.U16(22050);        // frq
    b.U32(0x00004000);   // loopOfsEnd
    b.U32(0x00000010);   // loopOfsStart
    // stream[0]
    b.I32(0x00000100);   // sampleOffset
    b.I16(1);             // adpcmParamIdx -> refers to adpcmParams[1]
    b.U16(0x1357);        // pad
    // stream[1]
    b.I32(0x00000200);   // sampleOffset
    b.I16(-1);            // adpcmParamIdx (unused channel sentinel)
    b.U16(0x2468);        // pad
    assert(b.size() == kPopSampleOfs);

    // sampleData: raw ADPCM audio, never swapped
    b.Fill(kPopSampleDataSize, 0x77);
    assert(b.size() == kPopTotalSize);

    return b.data();
}

void TestPopulatedStreams(esfa::interface::Registry& registry)
{
    const auto testFile = std::filesystem::temp_directory_path() / "esfa_pdt_populated_test.pdt";
    const auto roundtripFile = std::filesystem::temp_directory_path() / "esfa_pdt_populated_roundtrip.pdt";

    try
    {
        const auto beBytes = BuildPopulatedStreamsBytes();
        WriteTestFile(testFile, beBytes);

        auto pdt = RoundTrip(registry, testFile, roundtripFile, beBytes.size());

        // Parsed structure sanity
        assert(pdt->header.streamMax == 2);
        assert(pdt->streamPackList.size() == 2);
        assert(pdt->streamPackList[0] == kPopStreamPackOfs);
        assert(pdt->streamPackList[1] == 0);

        assert(pdt->adpcmParams.size() == 2);
        for (int record = 0; record < 2; ++record)
        {
            for (int i = 0; i < 16; ++i)
            {
                assert(pdt->adpcmParams[record].coefTab[i] ==
                       static_cast<int16_t>(0x0100 + record * 0x0100 + i));
            }
        }

        assert(pdt->streamPacks.size() == 2);
        const auto& pack = pdt->streamPacks[0];
        assert(pack.flag == 0x03);
        assert(pack.vol == 0x40);
        assert(pack.pan == 0x00);
        assert(pack.span == 0x00);
        assert(pack.auxA == 0x01);
        assert(pack.auxB == 0x00);
        assert(pack.frq == 22050);
        assert(pack.loopOfsEnd == 0x00004000u);
        assert(pack.loopOfsStart == 0x00000010u);
        assert(pack.stream[0].sampleOffset == 0x00000100);
        assert(pack.stream[0].adpcmParamIdx == 1);
        assert(pack.stream[0].pad == 0x1357);
        assert(pack.stream[1].sampleOffset == 0x00000200);
        assert(pack.stream[1].adpcmParamIdx == -1);
        assert(pack.stream[1].pad == 0x2468);
        assert(pdt->streamPacks[1].frq == 0);
        assert(pdt->streamPacks[1].stream[0].sampleOffset == 0);

        assert(pdt->sampleData.size() == kPopSampleDataSize);
        for (std::size_t i = 0; i < kPopSampleDataSize; ++i)
        {
            assert(pdt->sampleData[i] == static_cast<std::uint8_t>(0x77 + i));
        }

        // Byte-level round-trip: BE in, LE out
        const auto leBytes = ReadFile(roundtripFile);
        assert(leBytes.size() == beBytes.size());

        // Header
        Assert16Swapped(beBytes, leBytes, kPopHeaderOfs + 0x00); // version
        Assert16Swapped(beBytes, leBytes, kPopHeaderOfs + 0x02); // streamMax
        Assert32Swapped(beBytes, leBytes, kPopHeaderOfs + 0x04); // chanMax
        Assert32Swapped(beBytes, leBytes, kPopHeaderOfs + 0x08); // sampleFrq
        Assert32Swapped(beBytes, leBytes, kPopHeaderOfs + 0x0C); // maxBufs
        Assert32Swapped(beBytes, leBytes, kPopHeaderOfs + 0x10); // streamPackListOfs
        Assert32Swapped(beBytes, leBytes, kPopHeaderOfs + 0x14); // adpcmParamOfs
        Assert32Swapped(beBytes, leBytes, kPopHeaderOfs + 0x18); // streamPackOfs
        Assert32Swapped(beBytes, leBytes, kPopHeaderOfs + 0x1C); // sampleOfs

        // streamPackList: 2x u32
        Assert32Swapped(beBytes, leBytes, kPopStreamListOfs + 0x00);
        Assert32Swapped(beBytes, leBytes, kPopStreamListOfs + 0x04);

        // adpcmParams: 2 records with 16 int16 coefficients each
        for (int i = 0; i < 32; ++i)
        {
            Assert16Swapped(beBytes, leBytes, kPopAdpcmOfs + static_cast<std::size_t>(i) * 2);
        }

        // streamPacks[0]: single-byte fields preserved verbatim, multi-byte fields swapped
        AssertByteUnchanged(beBytes, leBytes, kPopStreamPackOfs + 0x00); // flag
        AssertByteUnchanged(beBytes, leBytes, kPopStreamPackOfs + 0x01); // vol
        AssertByteUnchanged(beBytes, leBytes, kPopStreamPackOfs + 0x02); // pan
        AssertByteUnchanged(beBytes, leBytes, kPopStreamPackOfs + 0x03); // span
        AssertByteUnchanged(beBytes, leBytes, kPopStreamPackOfs + 0x04); // auxA
        AssertByteUnchanged(beBytes, leBytes, kPopStreamPackOfs + 0x05); // auxB
        Assert16Swapped(beBytes, leBytes, kPopStreamPackOfs + 0x06);     // frq
        Assert32Swapped(beBytes, leBytes, kPopStreamPackOfs + 0x08);     // loopOfsEnd
        Assert32Swapped(beBytes, leBytes, kPopStreamPackOfs + 0x0C);     // loopOfsStart
        // stream[0]
        Assert32Swapped(beBytes, leBytes, kPopStreamPackOfs + 0x10);     // sampleOffset
        Assert16Swapped(beBytes, leBytes, kPopStreamPackOfs + 0x14);     // adpcmParamIdx
        Assert16Swapped(beBytes, leBytes, kPopStreamPackOfs + 0x16);     // pad
        // stream[1]
        Assert32Swapped(beBytes, leBytes, kPopStreamPackOfs + 0x18);     // sampleOffset
        Assert16Swapped(beBytes, leBytes, kPopStreamPackOfs + 0x1C);     // adpcmParamIdx
        Assert16Swapped(beBytes, leBytes, kPopStreamPackOfs + 0x1E);     // pad

        // sampleData: raw, never swapped
        for (std::size_t i = 0; i < kPopSampleDataSize; ++i)
        {
            AssertByteUnchanged(beBytes, leBytes, kPopSampleOfs + i);
        }

        assert(RemoveTestFiles(testFile, roundtripFile));
        std::cout << "TestPopulatedStreams: passed\n";
    }
    catch (...)
    {
        (void)RemoveTestFiles(testFile, roundtripFile);
        throw;
    }
}

} // namespace

int main()
{
    esfa::interface::Registry registry;
    gcesfa::RegisterDefaultFormats(registry);

    TestEmptyStreams(registry);
    TestPopulatedStreams(registry);

    std::cout << "pdt_gap_test: all assertions passed\n";
    return 0;
}
