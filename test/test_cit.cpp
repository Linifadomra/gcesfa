/**
 * @file test_cit.cpp
 *
 * Test suite for CIT chord table reader/writer.
 */

#include <any>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "gcesfa/formats/audio/cit.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;

// Header (0x10), two chord offsets, one scale pair offset, two chords, one
// scale pair and two scales.
std::vector<uint8_t> CreateSyntheticCit()
{
    std::vector<uint8_t> buf;

    PushU32BE(buf, 0);      // 0x00 padding
    PushTagBE(buf, "CITS"); // 0x04 magic
    PushU32BE(buf, 0x4C);   // 0x08 file length
    PushU16BE(buf, 2);      // 0x0C chord count
    PushU16BE(buf, 1);      // 0x0E scale pair count

    PushU32BE(buf, 0x1C);   // 0x10 chord 0 offset
    PushU32BE(buf, 0x24);   // 0x14 chord 1 offset
    PushU32BE(buf, 0x2C);   // 0x18 scale pair 0 offset

    for (int i = 0; i < 8; ++i) PushU8(buf, 0xAA); // 0x1C chord 0
    for (int i = 0; i < 8; ++i) PushU8(buf, 0xBB); // 0x24 chord 1

    PushU32BE(buf, 0x34);   // 0x2C scale A pointer
    PushU32BE(buf, 0x40);   // 0x30 scale B pointer

    for (int i = 0; i < 12; ++i) PushU8(buf, 0xCC); // 0x34 scale A
    for (int i = 0; i < 12; ++i) PushU8(buf, 0xDD); // 0x40 scale B

    assert(buf.size() == 0x4C);
    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_cit...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterCit(registry);
        std::any ctx;

        auto synthetic = CreateSyntheticCit();

        // 1. Parse big-endian table
        auto inStream = std::make_shared<esfa::stream::MemoryStream>(synthetic);
        esfa::binary::Reader reader(inStream);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta meta{"cit", 0, static_cast<uint32_t>(synthetic.size()), "chord.cit"};
        auto parsed = registry.Parse("cit", reader, meta, ctx);
        assert(parsed != nullptr);

        // 2. Export native / little-endian
        auto outStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer writer(outStream);
        writer.SetEndianness(esfa::bit::Endianness::Native);
        registry.Export("cit", writer, parsed, ctx);
        writer.Close();

        const auto& exported = outStream->GetBuffer();
        assert(exported.size() == synthetic.size());

        // 3. In-place swap matches export
        auto swapped = synthetic;
        gcesfa::formats::SwapCitInPlace(swapped.data(), swapped.size());
        assert(swapped == exported);

        // 4. Header scalars are little-endian
        assert(exported[0x04] == 'C' && exported[0x05] == 'I' && exported[0x06] == 'T' && exported[0x07] == 'S');
        assert(exported[0x08] == 0x4C);                           // file length
        assert(exported[0x0C] == 0x02 && exported[0x0D] == 0x00); // chord count = 2
        assert(exported[0x0E] == 0x01 && exported[0x0F] == 0x00); // scale pair count = 1

        // 5. Offsets and scale pair pointers are little-endian
        assert(exported[0x10] == 0x1C); // chord 0 offset
        assert(exported[0x14] == 0x24); // chord 1 offset
        assert(exported[0x18] == 0x2C); // scale pair offset
        assert(exported[0x2C] == 0x34); // scale A pointer
        assert(exported[0x30] == 0x40); // scale B pointer

        // 6. Chords and scales are plain bytes and stay as they are
        for (size_t i = 0x1C; i < 0x24; ++i) assert(exported[i] == 0xAA);
        for (size_t i = 0x34; i < 0x40; ++i) assert(exported[i] == 0xCC);
        for (size_t i = 0x40; i < 0x4C; ++i) assert(exported[i] == 0xDD);

        std::cout << "test_cit: passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "test_cit failed: " << e.what() << "\n";
        return 1;
    }
}
