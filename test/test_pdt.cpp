// test/test_pdt.cpp
//
// Verifies PDT (MSM_STREAM_HEADER) endian conversion.

#include <cassert>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <stdexcept>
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
constexpr std::size_t kBodySize = 8;
constexpr std::size_t kTotalFileSize = kHeaderSize + kBodySize;

class BeBuilder
{
public:
    void U16(std::uint16_t v)
    {
        bytes_.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
        bytes_.push_back(static_cast<std::uint8_t>(v & 0xFF));
    }

    void U32(std::uint32_t v)
    {
        bytes_.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFF));
        bytes_.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFF));
        bytes_.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
        bytes_.push_back(static_cast<std::uint8_t>(v & 0xFF));
    }

    void Fill(std::size_t count, std::uint8_t base)
    {
        for (std::size_t i = 0; i < count; ++i)
        {
            bytes_.push_back(static_cast<std::uint8_t>(base + i));
        }
    }

    const std::vector<std::uint8_t>& data() const { return bytes_; }

private:
    std::vector<std::uint8_t> bytes_;
};

std::vector<std::uint8_t> BuildBePdtBytes()
{
    BeBuilder b;
    b.U16(1);          // version (MSM_PDT_FILE_VERSION)
    b.U16(4);          // streamMax
    b.U32(2);          // chanMax
    b.U32(32000);      // sampleFrq
    b.U32(8);          // maxBufs
    b.U32(0x20);       // streamPackListOfs
    b.U32(0x24);       // adpcmParamOfs
    b.U32(0x26);       // streamPackOfs
    b.U32(0x28);       // sampleOfs
    b.Fill(kBodySize, 0x50); // body, preserved verbatim
    return b.data();
}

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

} // namespace

int main()
{
    const std::filesystem::path testFile =
        std::filesystem::temp_directory_path() / "esfa_pdt_gap_test.pdt";
    const std::filesystem::path roundtripFile =
        std::filesystem::temp_directory_path() / "esfa_pdt_gap_roundtrip.pdt";

    try
    {
        WriteTestFile(testFile, BuildBePdtBytes());

        esfa::interface::Registry registry;
        gcesfa::RegisterDefaultFormats(registry);

        esfa::interface::AssetMeta meta;
        meta.name = "pdt";
        meta.offset = 0;
        meta.size = kTotalFileSize;
        meta.sourceFile = testFile;

        auto fileStream = std::make_shared<esfa::stream::FileStream>(
            testFile, esfa::stream::FileMode::Read);
        auto bounded = std::make_shared<esfa::stream::BoundedStream>(
            fileStream, meta.offset, meta.size);

        esfa::binary::Reader reader(bounded);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        std::any ctx;
        auto parsed = registry.Parse("pdt", reader, meta, ctx);
        auto bePdt = std::static_pointer_cast<PdtContainer>(parsed);

        assert(bePdt->header.version == 1);
        assert(bePdt->header.streamMax == 4);
        assert(bePdt->header.chanMax == 2);
        assert(bePdt->header.sampleFrq == 32000);
        assert(bePdt->header.maxBufs == 8);
        assert(bePdt->header.streamPackListOfs == 0x20);
        assert(bePdt->header.adpcmParamOfs == 0x24);
        assert(bePdt->header.streamPackOfs == 0x26);
        assert(bePdt->header.sampleOfs == 0x28);
        assert(bePdt->bodyRaw.size() == kBodySize);

        auto outFileStream = std::make_shared<esfa::stream::FileStream>(
            roundtripFile, esfa::stream::FileMode::Write);
        auto outBounded = std::make_shared<esfa::stream::BoundedStream>(
            outFileStream, 0, meta.size);

        esfa::binary::Writer writer(outBounded);
        writer.SetEndianness(esfa::bit::Endianness::Little);

        registry.Export("pdt", writer, bePdt, ctx);
        writer.Close();

        assert(std::filesystem::file_size(roundtripFile) == kTotalFileSize);

        const auto beBytes = ReadFile(testFile);
        const auto leBytes = ReadFile(roundtripFile);

        Assert16Swapped(beBytes, leBytes, 0x00); // version
        Assert16Swapped(beBytes, leBytes, 0x02); // streamMax
        Assert32Swapped(beBytes, leBytes, 0x04); // chanMax
        Assert32Swapped(beBytes, leBytes, 0x08); // sampleFrq
        Assert32Swapped(beBytes, leBytes, 0x0C); // maxBufs
        Assert32Swapped(beBytes, leBytes, 0x10); // streamPackListOfs
        Assert32Swapped(beBytes, leBytes, 0x14); // adpcmParamOfs
        Assert32Swapped(beBytes, leBytes, 0x18); // streamPackOfs
        Assert32Swapped(beBytes, leBytes, 0x1C); // sampleOfs

        for (std::size_t i = 0; i < kBodySize; ++i)
        {
            assert(leBytes[kHeaderSize + i] == beBytes[kHeaderSize + i]);
        }

        std::filesystem::remove(testFile);
        std::filesystem::remove(roundtripFile);

        std::cout << "pdt_gap_test: all assertions passed\n";
        return 0;
    }
    catch (...)
    {
        std::filesystem::remove(testFile);
        std::filesystem::remove(roundtripFile);
        throw;
    }
}
