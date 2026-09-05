/**
 * @file test_stb.cpp
 *
 * Test suite for JSystem JStudio STB reader and writer.
 */

#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "gcesfa/formats/jstudio/stb.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;

std::vector<uint8_t> CreateSyntheticStb()
{
    std::vector<uint8_t> buf(0x20, 0);

    buf[0] = 'S';
    buf[1] = 'T';
    buf[2] = 'B';
    buf[3] = 0x00;

    buf[4] = 0xFE;
    buf[5] = 0xFF;
    buf[6] = 0x00;
    buf[7] = 0x01;

    buf[8]  = 0x00;
    buf[9]  = 0x00;
    buf[10] = 0x00;
    buf[11] = 0x20;

    const char target[] = "jstudio";
    for (size_t i = 0; i < 7; ++i) {
        buf[0x10 + i] = static_cast<uint8_t>(target[i]);
    }

    buf[0x1E] = 0x00;
    buf[0x1F] = 0x02;

    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_stb...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterStb(registry);
        std::any ctx;

        auto syntheticStb = CreateSyntheticStb();
        auto stbInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticStb);
        esfa::binary::Reader stbReader(stbInStream);
        stbReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta stbMeta{
            "stb", 0, static_cast<uint32_t>(syntheticStb.size()), "test.stb"};
        auto parsedStb = registry.Parse("stb", stbReader, stbMeta, ctx);
        assert(parsedStb != nullptr);

        auto stb = std::static_pointer_cast<gcesfa::formats::StbFile>(parsedStb);
        assert(stb->header.signature[0] == 'S');
        assert(stb->header.signature[1] == 'T');
        assert(stb->header.signature[2] == 'B');
        assert(stb->header.byteOrder == gcesfa::formats::kStbByteOrderMark);
        assert(stb->header.version == 1);
        assert(stb->header.fileSize == 0x20);
        assert(stb->header.blockCount == 0);
        assert(stb->header.target.name[0] == 'j');
        assert(stb->header.target.targetVersion == 2);
        assert(stb->blocks.empty());

        auto stbOutStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer stbWriter(stbOutStream);
        stbWriter.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("stb", stbWriter, stb, ctx);
        stbWriter.Close();

        const auto& exportedStbBytes = stbOutStream->GetBuffer();
        assert(!exportedStbBytes.empty());
        assert(exportedStbBytes.size() == syntheticStb.size());

        std::cout << "test_stb: Synthetic STB tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_stb failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
