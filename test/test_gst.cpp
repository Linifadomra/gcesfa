/**
 * @file test_gst.cpp
 *
 * Test suite for the GST ghost replay reader/writer.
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
#include "gcesfa/formats/scene/gst.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;

uint16_t ReadU16LE(const std::vector<uint8_t>& buf, size_t offset)
{
    return static_cast<uint16_t>(buf[offset] | (static_cast<uint16_t>(buf[offset + 1]) << 8));
}

uint32_t ReadU32LE(const std::vector<uint8_t>& buf, size_t offset)
{
    return static_cast<uint32_t>(buf[offset]) | (static_cast<uint32_t>(buf[offset + 1]) << 8) |
           (static_cast<uint32_t>(buf[offset + 2]) << 16) | (static_cast<uint32_t>(buf[offset + 3]) << 24);
}

std::vector<uint8_t> CreateSyntheticGst()
{
    std::vector<uint8_t> buf;

    // Packet 0.
    PushU8(buf, 0x00);       // 0x00 frame index
    PushU8(buf, 0x14);       // 0x01 packet size
    PushU16BE(buf, 0x2031);  // 0x02 flags
    PushU16BE(buf, 0x1122);  // 0x04 position x
    PushU16BE(buf, 0x3344);  // 0x06 position y
    PushU16BE(buf, 0x5566);  // 0x08 position z
    PushU8(buf, 'r');        // 0x0A animation name
    PushU8(buf, 'u');
    PushU8(buf, 'n');
    PushU8(buf, 0x00);
    PushU32BE(buf, 0xAABBCCDD); // 0x0E animation hash
    PushU16BE(buf, 0x7788);     // 0x12 animation frame

    // Packet 1.
    PushU8(buf, 0x01);       // 0x14 frame index
    PushU8(buf, 0x10);       // 0x15 packet size
    PushU16BE(buf, 0x1CCE);  // 0x16 flags
    PushU8(buf, 0x11);       // 0x18 velocity
    PushU8(buf, 0x22);
    PushU8(buf, 0x33);
    PushU8(buf, 0x44);       // 0x1B scale
    PushU8(buf, 0x55);
    PushU8(buf, 0x66);
    PushU8(buf, 0x77);       // 0x1E rotation x
    PushU8(buf, 0x88);       // 0x1F rotation y
    PushU8(buf, 0x99);       // 0x20 rotation z
    PushU8(buf, 0xAA);       // 0x21 track weight 0
    PushU8(buf, 0xBB);       // 0x22 track weight 1
    PushU8(buf, 0xCC);       // 0x23 animation rate

    assert(buf.size() == 0x24);
    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_gst...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterGst(registry);
        std::any ctx;

        auto synthetic = CreateSyntheticGst();

        // 1. Parse big-endian ghost data
        auto inStream = std::make_shared<esfa::stream::MemoryStream>(synthetic);
        esfa::binary::Reader reader(inStream);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta meta{"gst", 0, static_cast<uint32_t>(synthetic.size()), "HoneyBeeKingdomGalaxy.gst"};
        auto parsed = registry.Parse("gst", reader, meta, ctx);
        assert(parsed != nullptr);

        // 2. Export native / little-endian
        auto outStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer writer(outStream);
        writer.SetEndianness(esfa::bit::Endianness::Native);
        registry.Export("gst", writer, parsed, ctx);
        writer.Close();

        const auto& exported = outStream->GetBuffer();
        assert(exported.size() == synthetic.size());

        // 3. In-place swap matches export
        auto swapped = synthetic;
        gcesfa::formats::SwapGstInPlace(swapped.data(), swapped.size());
        assert(swapped == exported);

        // 4. Packet 0 header and wider fields are little-endian
        assert(exported[0x00] == 0x00);
        assert(exported[0x01] == 0x14);
        assert(ReadU16LE(exported, 0x02) == 0x2031);
        assert(ReadU16LE(exported, 0x04) == 0x1122);
        assert(ReadU16LE(exported, 0x06) == 0x3344);
        assert(ReadU16LE(exported, 0x08) == 0x5566);
        assert(ReadU32LE(exported, 0x0E) == 0xAABBCCDD);
        assert(ReadU16LE(exported, 0x12) == 0x7788);

        // 5. The animation name is a plain string and stays as it is
        assert(exported[0x0A] == 'r' && exported[0x0B] == 'u' && exported[0x0C] == 'n' && exported[0x0D] == 0x00);

        // 6. Packet 1 header is little-endian
        assert(exported[0x14] == 0x01);
        assert(exported[0x15] == 0x10);
        assert(ReadU16LE(exported, 0x16) == 0x1CCE);

        // 7. Packet 1 byte fields stay as they are
        for (size_t i = 0x18; i < 0x24; ++i) {
            assert(exported[i] == synthetic[i]);
        }

        std::cout << "test_gst: passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "test_gst failed: " << e.what() << "\n";
        return 1;
    }
}
