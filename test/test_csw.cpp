/**
 * @file test_csw.cpp
 *
 * Test suite for the Wii Remote speaker wave bank reader/writer.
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
#include "gcesfa/formats/audio/csw.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;

// Sound offset table (0x08), then two sounds with a header and samples each.
std::vector<uint8_t> CreateSyntheticCsw()
{
    std::vector<uint8_t> buf;

    PushU32BE(buf, 0x2E);       // 0x00 total size
    PushU32BE(buf, 2);          // 0x04 wave count
    PushU32BE(buf, 0x10);       // 0x08 wave 0 offset
    PushU32BE(buf, 0x20);       // 0x0C wave 1 offset

    PushU32BE(buf, 4); PushU32BE(buf, 0); PushU32BE(buf, 4);
    for (int i = 0; i < 4; ++i) PushU8(buf, 0x11);

    PushU32BE(buf, 2); PushU32BE(buf, 0); PushU32BE(buf, 2);
    for (int i = 0; i < 2; ++i) PushU8(buf, 0x22);

    assert(buf.size() == 0x2E);
    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_csw...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterCsw(registry);
        std::any ctx;

        auto synthetic = CreateSyntheticCsw();

        // 1. Parse big-endian bank
        auto inStream = std::make_shared<esfa::stream::MemoryStream>(synthetic);
        esfa::binary::Reader reader(inStream);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta meta{"csw", 0, static_cast<uint32_t>(synthetic.size()), "spkwave.csw"};
        auto parsed = registry.Parse("csw", reader, meta, ctx);
        assert(parsed != nullptr);

        // 2. Export native / little-endian
        auto outStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer writer(outStream);
        writer.SetEndianness(esfa::bit::Endianness::Native);
        registry.Export("csw", writer, parsed, ctx);
        writer.Close();

        const auto& exported = outStream->GetBuffer();
        assert(exported.size() == synthetic.size());

        // 3. In-place swap matches export
        auto swapped = synthetic;
        gcesfa::formats::SwapCswInPlace(swapped.data(), swapped.size());
        assert(swapped == exported);

        // 4. Header and wave headers are little-endian
        assert(exported[0x00] == 0x2E); // total size
        assert(exported[0x04] == 0x02); // wave count
        assert(exported[0x08] == 0x10); // wave 0 offset
        assert(exported[0x0C] == 0x20); // wave 1 offset
        assert(exported[0x10] == 0x04); // wave 0 size
        assert(exported[0x18] == 0x04); // wave 0 loop end
        assert(exported[0x20] == 0x02); // wave 1 size
        for (size_t i = 0; i < 4; ++i) {
            assert(exported[0x1C + i] == 0x11); // wave 0 samples untouched
        }

        std::cout << "test_csw: passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "test_csw failed: " << e.what() << "\n";
        return 1;
    }
}
