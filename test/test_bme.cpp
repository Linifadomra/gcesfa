/**
 * @file test_bme.cpp
 *
 * Test suite for BME melody reader/writer.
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
#include "gcesfa/formats/audio/bme.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;

uint32_t ReadU32LE(const std::vector<uint8_t>& buf, size_t offset)
{
    return static_cast<uint32_t>(buf[offset]) | (static_cast<uint32_t>(buf[offset + 1]) << 8) |
           (static_cast<uint32_t>(buf[offset + 2]) << 16) | (static_cast<uint32_t>(buf[offset + 3]) << 24);
}

std::vector<uint8_t> CreateSyntheticBme()
{
    std::vector<uint8_t> buf;

    PushU32BE(buf, 3);      // 0x00 entry count
    PushU32BE(buf, 0x20);   // 0x04 entry 0 start offset
    PushU32BE(buf, 0x24);   // 0x08 entry 1 start offset
    PushU32BE(buf, 0x28);   // 0x0C entry 2 start offset

    for (int i = 0; i < 0x1C; ++i) PushU8(buf, 0xAA); // 0x10 OpCode stream

    assert(buf.size() == 0x2C);
    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_bme...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterBme(registry);
        std::any ctx;

        auto synthetic = CreateSyntheticBme();

        // 1. Parse big-endian header
        auto inStream = std::make_shared<esfa::stream::MemoryStream>(synthetic);
        esfa::binary::Reader reader(inStream);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta meta{"bme", 0, static_cast<uint32_t>(synthetic.size()), "defaultme.bme"};
        auto parsed = registry.Parse("bme", reader, meta, ctx);
        assert(parsed != nullptr);

        // 2. Export native / little-endian
        auto outStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer writer(outStream);
        writer.SetEndianness(esfa::bit::Endianness::Native);
        registry.Export("bme", writer, parsed, ctx);
        writer.Close();

        const auto& exported = outStream->GetBuffer();
        assert(exported.size() == synthetic.size());

        // 3. In-place swap matches export
        auto swapped = synthetic;
        gcesfa::formats::SwapBmeInPlace(swapped.data(), swapped.size());
        assert(swapped == exported);

        // 4. Entry count and start offsets are little-endian
        assert(ReadU32LE(exported, 0x00) == 3);
        assert(ReadU32LE(exported, 0x04) == 0x20);
        assert(ReadU32LE(exported, 0x08) == 0x24);
        assert(ReadU32LE(exported, 0x0C) == 0x28);

        // 5. The OpCode stream is a plain byte stream and stays as it is
        for (size_t i = 0x10; i < exported.size(); ++i) assert(exported[i] == 0xAA);

        std::cout << "test_bme: passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "test_bme failed: " << e.what() << "\n";
        return 1;
    }
}
