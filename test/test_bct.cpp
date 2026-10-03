/**
 * @file test_bct.cpp
 *
 * Test suite for the Wii Remote speaker table reader/writer.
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
#include "gcesfa/formats/audio/bct.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;

// Header (0x10)
std::vector<uint8_t> CreateSyntheticBct()
{
    std::vector<uint8_t> buf;

    PushU32BE(buf, 2);    // 0x00 count
    PushU32BE(buf, 0x10); // 0x04 parameters offset
    PushU32BE(buf, 0x20); // 0x08 names offset
    PushU32BE(buf, 1);    // 0x0C initialized flag, never swapped

    PushU16BE(buf, 0x1234); PushU8(buf, 0x00); PushU8(buf, 0x00); PushU16BE(buf, 0x5678); PushU16BE(buf, 0);
    PushU16BE(buf, 0x9ABC); PushU8(buf, 0x00); PushU8(buf, 0x00); PushU16BE(buf, 0xDEF0); PushU16BE(buf, 0);

    PushU32BE(buf, 0x28);       // name 0 offset
    PushU32BE(buf, 0x2A);       // name 1 offset

    PushU8(buf, 'a'); PushU8(buf, 0x00);
    PushU8(buf, 'b'); PushU8(buf, 0x00);

    assert(buf.size() == 0x2C);
    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_bct...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterBct(registry);
        std::any ctx;

        auto synthetic = CreateSyntheticBct();

        // 1. Parse big-endian table
        auto inStream = std::make_shared<esfa::stream::MemoryStream>(synthetic);
        esfa::binary::Reader reader(inStream);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta meta{"bct", 0, static_cast<uint32_t>(synthetic.size()), "spktable.bct"};
        auto parsed = registry.Parse("bct", reader, meta, ctx);
        assert(parsed != nullptr);

        // 2. Export native / little-endian
        auto outStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer writer(outStream);
        writer.SetEndianness(esfa::bit::Endianness::Native);
        registry.Export("bct", writer, parsed, ctx);
        writer.Close();

        const auto& exported = outStream->GetBuffer();
        assert(exported.size() == synthetic.size());

        // 3. In-place swap matches export
        auto swapped = synthetic;
        gcesfa::formats::SwapBctInPlace(swapped.data(), swapped.size());
        assert(swapped == exported);

        // 4. Header and parameters are little-endian
        assert(exported[0x00] == 0x02); // count
        assert(exported[0x04] == 0x10); // parameters offset
        assert(exported[0x08] == 0x20); // names offset
        assert(exported[0x0C] == 0x00 && exported[0x0D] == 0x00 && exported[0x0E] == 0x00 && exported[0x0F] == 0x01);
        assert(exported[0x10] == 0x34 && exported[0x11] == 0x12); // wave id
        assert(exported[0x14] == 0x78 && exported[0x15] == 0x56); // release time
        assert(exported[0x20] == 0x28);                           // name 0 offset
        assert(exported[0x24] == 0x2A);                           // name 1 offset
        assert(exported[0x28] == 'a');                            // name bytes untouched

        std::cout << "test_bct: passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "test_bct failed: " << e.what() << "\n";
        return 1;
    }
}
