/**
 * @file test_bfn.cpp
 *
 * Test suite for the Nintendo JSystem BFN (.bfn) binary font reader and writer in GCESFA.
 */

#include <cassert>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/bounded_stream.hpp"
#include "esfa/processing/stream/file_stream.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "gcesfa/formats/bfn.hpp"

namespace {

void PushU8(std::vector<uint8_t>& buf, uint8_t val)
{
    buf.push_back(val);
}

void PushU16BE(std::vector<uint8_t>& buf, uint16_t val)
{
    buf.push_back(static_cast<uint8_t>((val >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>(val & 0xFF));
}

void PushU32BE(std::vector<uint8_t>& buf, uint32_t val)
{
    buf.push_back(static_cast<uint8_t>((val >> 24) & 0xFF));
    buf.push_back(static_cast<uint8_t>((val >> 16) & 0xFF));
    buf.push_back(static_cast<uint8_t>((val >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>(val & 0xFF));
}

void PushU64BE(std::vector<uint8_t>& buf, uint64_t val)
{
    for (int i = 7; i >= 0; --i) {
        buf.push_back(static_cast<uint8_t>((val >> (i * 8)) & 0xFF));
    }
}

void PadTo32(std::vector<uint8_t>& buf, uint32_t start)
{
    while ((buf.size() - start) % 32 != 0) {
        PushU8(buf, 0);
    }
}

std::vector<uint8_t> ReadFile(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    assert(file.is_open());
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

std::vector<uint8_t> BuildTestBfnBytes()
{
    std::vector<uint8_t> buf;

    // 0. BFN Header (32 bytes = 0x20)
    PushU64BE(buf, 0x464F4E5462666E31ULL); // 'FONT' 'bfn1'
    PushU32BE(buf, 0);                     // fileSize placeholder
    PushU32BE(buf, 4);                     // blockNum: INF1, WID1, MAP1, GLY1
    for (int i = 0; i < 16; ++i) PushU8(buf, 0);

    // 1. INF1 Block
    uint32_t infStart = static_cast<uint32_t>(buf.size());
    PushU32BE(buf, 0x494E4631);            // 'INF1'
    PushU32BE(buf, 0);                     // size placeholder
    PushU16BE(buf, 1);                     // fontType
    PushU16BE(buf, 18);                    // ascent
    PushU16BE(buf, 6);                     // descent
    PushU16BE(buf, 24);                    // width
    PushU16BE(buf, 24);                    // leading
    PushU16BE(buf, 0x20);                  // defaultCode
    PadTo32(buf, infStart);
    uint32_t infSize = static_cast<uint32_t>(buf.size() - infStart);
    buf[infStart + 4] = static_cast<uint8_t>((infSize >> 24) & 0xFF);
    buf[infStart + 5] = static_cast<uint8_t>((infSize >> 16) & 0xFF);
    buf[infStart + 6] = static_cast<uint8_t>((infSize >> 8) & 0xFF);
    buf[infStart + 7] = static_cast<uint8_t>(infSize & 0xFF);

    // 2. WID1 Block
    uint32_t widStart = static_cast<uint32_t>(buf.size());
    PushU32BE(buf, 0x57494431);            // 'WID1'
    PushU32BE(buf, 0);                     // size placeholder
    PushU16BE(buf, 0x20);                  // startCode
    PushU16BE(buf, 0x7E);                  // endCode
    for (int i = 0; i < 16; ++i) {         // width table (2 bytes per char)
        PushU8(buf, static_cast<uint8_t>(i));
        PushU8(buf, static_cast<uint8_t>(i + 1));
    }
    PadTo32(buf, widStart);
    uint32_t widSize = static_cast<uint32_t>(buf.size() - widStart);
    buf[widStart + 4] = static_cast<uint8_t>((widSize >> 24) & 0xFF);
    buf[widStart + 5] = static_cast<uint8_t>((widSize >> 16) & 0xFF);
    buf[widStart + 6] = static_cast<uint8_t>((widSize >> 8) & 0xFF);
    buf[widStart + 7] = static_cast<uint8_t>(widSize & 0xFF);

    // 3. MAP1 Block
    uint32_t mapStart = static_cast<uint32_t>(buf.size());
    PushU32BE(buf, 0x4D415031);            // 'MAP1'
    PushU32BE(buf, 0);                     // size placeholder
    PushU16BE(buf, 1);                     // mappingMethod
    PushU16BE(buf, 0x20);                  // startCode
    PushU16BE(buf, 0x7E);                  // endCode
    PushU16BE(buf, 4);                     // numEntries
    PushU16BE(buf, 0);                     // leading
    for (int i = 0; i < 8; ++i) {          // map entries
        PushU8(buf, static_cast<uint8_t>(i));
    }
    PadTo32(buf, mapStart);
    uint32_t mapSize = static_cast<uint32_t>(buf.size() - mapStart);
    buf[mapStart + 4] = static_cast<uint8_t>((mapSize >> 24) & 0xFF);
    buf[mapStart + 5] = static_cast<uint8_t>((mapSize >> 16) & 0xFF);
    buf[mapStart + 6] = static_cast<uint8_t>((mapSize >> 8) & 0xFF);
    buf[mapStart + 7] = static_cast<uint8_t>(mapSize & 0xFF);

    // 4. GLY1 Block
    uint32_t glyStart = static_cast<uint32_t>(buf.size());
    PushU32BE(buf, 0x474C5931);            // 'GLY1'
    PushU32BE(buf, 0);                     // size placeholder
    PushU16BE(buf, 0x20);                  // startCode
    PushU16BE(buf, 0x7E);                  // endCode
    PushU16BE(buf, 12);                    // cellWidth
    PushU16BE(buf, 16);                    // cellHeight
    PushU32BE(buf, 32);                    // textureSize
    PushU16BE(buf, 0);                     // textureFormat (I4)
    PushU16BE(buf, 8);                     // numRows
    PushU16BE(buf, 8);                     // numColumns
    PushU16BE(buf, 96);                    // textureWidth
    PushU16BE(buf, 128);                   // textureHeight
    PushU16BE(buf, 0);                     // padding
    for (int i = 0; i < 32; ++i) {         // glyph texture data
        PushU8(buf, static_cast<uint8_t>(i));
    }
    PadTo32(buf, glyStart);
    uint32_t glySize = static_cast<uint32_t>(buf.size() - glyStart);
    buf[glyStart + 4] = static_cast<uint8_t>((glySize >> 24) & 0xFF);
    buf[glyStart + 5] = static_cast<uint8_t>((glySize >> 16) & 0xFF);
    buf[glyStart + 6] = static_cast<uint8_t>((glySize >> 8) & 0xFF);
    buf[glyStart + 7] = static_cast<uint8_t>(glySize & 0xFF);

    // Align file size to 32 bytes
    while (buf.size() % 32 != 0) {
        PushU8(buf, 0);
    }

    // Patch BFN fileSize
    uint32_t totalLen = static_cast<uint32_t>(buf.size());
    buf[8] = static_cast<uint8_t>((totalLen >> 24) & 0xFF);
    buf[9] = static_cast<uint8_t>((totalLen >> 16) & 0xFF);
    buf[10] = static_cast<uint8_t>((totalLen >> 8) & 0xFF);
    buf[11] = static_cast<uint8_t>(totalLen & 0xFF);

    return buf;
}

} // anonymous namespace

int main()
{
    std::cout << "Starting test_bfn...\n";

    esfa::interface::Registry registry;
    gcesfa::formats::RegisterBfn(registry);

    std::filesystem::path tempDir = "./scratch_test_bfn";
    std::filesystem::create_directories(tempDir);
    std::filesystem::path testFile = tempDir / "test_font.bfn";
    std::filesystem::path roundtripFile = tempDir / "test_font_le.bfn";

    try {
        // 1. Build synthetic test BFN
        auto bfnBytes = BuildTestBfnBytes();
        {
            std::ofstream out(testFile, std::ios::binary);
            out.write(reinterpret_cast<const char*>(bfnBytes.data()), static_cast<std::streamsize>(bfnBytes.size()));
        }

        // 2. Parse Big-Endian BFN
        auto fileStream = std::make_shared<esfa::stream::FileStream>(testFile, esfa::stream::FileMode::Read);
        esfa::interface::AssetMeta meta{"bfn", 0, static_cast<uint32_t>(bfnBytes.size()), testFile};
        auto boundedStream = std::make_shared<esfa::stream::BoundedStream>(fileStream, meta.offset, meta.size);
        esfa::binary::Reader reader(boundedStream);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        std::any ctx;
        auto parsed = registry.Parse("bfn", reader, meta, ctx);
        auto bfn = std::static_pointer_cast<gcesfa::formats::BfnFile>(parsed);

        // Verify BFN Header
        assert(bfn->header.magic == 0x464F4E5462666E31ULL); // 'FONT' 'bfn1'
        assert(bfn->header.blockNum == 4);
        assert(bfn->blocks.size() == 4);

        // Verify INF1 Block
        assert(bfn->blocks[0].kind == gcesfa::formats::BfnBlockKind::Inf1);
        assert(bfn->blocks[0].inf1.fontType == 1);
        assert(bfn->blocks[0].inf1.ascent == 18);
        assert(bfn->blocks[0].inf1.descent == 6);
        assert(bfn->blocks[0].inf1.width == 24);
        assert(bfn->blocks[0].inf1.leading == 24);
        assert(bfn->blocks[0].inf1.defaultCode == 0x20);

        // Verify WID1 Block
        assert(bfn->blocks[1].kind == gcesfa::formats::BfnBlockKind::Wid1);
        assert(bfn->blocks[1].wid1.startCode == 0x20);
        assert(bfn->blocks[1].wid1.endCode == 0x7E);
        assert(bfn->blocks[1].wid1.data.size() == 52);

        // Verify MAP1 Block
        assert(bfn->blocks[2].kind == gcesfa::formats::BfnBlockKind::Map1);
        assert(bfn->blocks[2].map1.mappingMethod == 1);
        assert(bfn->blocks[2].map1.startCode == 0x20);
        assert(bfn->blocks[2].map1.endCode == 0x7E);
        assert(bfn->blocks[2].map1.numEntries == 4);
        assert(bfn->blocks[2].map1.data.size() == 14);

        // Verify GLY1 Block
        assert(bfn->blocks[3].kind == gcesfa::formats::BfnBlockKind::Gly1);
        assert(bfn->blocks[3].gly1.startCode == 0x20);
        assert(bfn->blocks[3].gly1.endCode == 0x7E);
        assert(bfn->blocks[3].gly1.cellWidth == 12);
        assert(bfn->blocks[3].gly1.cellHeight == 16);
        assert(bfn->blocks[3].gly1.textureSize == 32);
        assert(bfn->blocks[3].gly1.textureFormat == 0);
        assert(bfn->blocks[3].gly1.numRows == 8);
        assert(bfn->blocks[3].gly1.numColumns == 8);
        assert(bfn->blocks[3].gly1.textureWidth == 96);
        assert(bfn->blocks[3].gly1.textureHeight == 128);
        assert(bfn->blocks[3].gly1.data.size() == 32);

        // 3. Export to Native Little-Endian
        auto outFileStream = std::make_shared<esfa::stream::FileStream>(roundtripFile, esfa::stream::FileMode::Write);
        auto outBounded = std::make_shared<esfa::stream::BoundedStream>(outFileStream, 0, 1024 * 1024);
        esfa::binary::Writer writer(outBounded);
        writer.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("bfn", writer, bfn, ctx);
        writer.Close();

        auto leFile = ReadFile(roundtripFile);
        uint64_t sigLE = 0;
        std::memcpy(&sigLE, leFile.data(), 8);
        assert(sigLE == 0x464F4E5462666E31ULL);
        assert(leFile.size() % 32 == 0);
        assert(leFile.size() == bfnBytes.size());

        std::filesystem::remove(testFile);
        std::filesystem::remove(roundtripFile);
        std::filesystem::remove(tempDir);

        std::cout << "test_bfn: Synthetic BFN tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_bfn failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
