/**
 * @file test_brs.cpp
 *
 * Test suite for BRS remix sequence reader/writer.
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
#include "gcesfa/formats/audio/brs.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;

uint32_t ReadU32LE(const std::vector<uint8_t>& buf, size_t offset)
{
    return static_cast<uint32_t>(buf[offset]) | (static_cast<uint32_t>(buf[offset + 1]) << 8) |
           (static_cast<uint32_t>(buf[offset + 2]) << 16) | (static_cast<uint32_t>(buf[offset + 3]) << 24);
}

std::vector<uint8_t> CreateSyntheticBrs()
{
    std::vector<uint8_t> buf;

    PushU32BE(buf, 2);      // 0x00 sequence count
    PushU32BE(buf, 0x0C);   // 0x04 sequence 0 offset
    PushU32BE(buf, 0x40);   // 0x08 sequence 1 offset

    // Sequence 0, one track with two notes.
    PushU32BE(buf, 1);      // 0x0C track count
    PushU32BE(buf, 2);      // 0x10 note count
    PushU32BE(buf, 0x10);   // 0x14 unknown
    PushU32BE(buf, 0x20);   // 0x18 unknown
    PushU32BE(buf, 0x00010007); // 0x1C instrument
    PushU32BE(buf, 0x30);   // 0x20 key 0 key
    PushU32BE(buf, 0x40);   // 0x24 key 0 velocity
    PushU32BE(buf, 0x50);   // 0x28 key 0 duration
    PushU32BE(buf, 0x60);   // 0x2C key 0 delay
    PushU32BE(buf, 0x31);   // 0x30 key 1 key
    PushU32BE(buf, 0x41);   // 0x34 key 1 velocity
    PushU32BE(buf, 0x51);   // 0x38 key 1 duration
    PushU32BE(buf, 0x61);   // 0x3C key 1 delay

    // Sequence 1, two tracks with one note each.
    PushU32BE(buf, 2);      // 0x40 track count
    PushU32BE(buf, 1);      // 0x44 note count
    PushU32BE(buf, 0x70);   // 0x48 unknown
    PushU32BE(buf, 0x00020008); // 0x4C instrument 0
    PushU32BE(buf, 0x80);   // 0x50 key 0 key
    PushU32BE(buf, 0x81);   // 0x54 key 0 velocity
    PushU32BE(buf, 0x82);   // 0x58 key 0 duration
    PushU32BE(buf, 0x83);   // 0x5C key 0 delay
    PushU32BE(buf, 0x00030009); // 0x60 instrument 1
    PushU32BE(buf, 0x90);   // 0x64 key 0 key
    PushU32BE(buf, 0x91);   // 0x68 key 0 velocity
    PushU32BE(buf, 0x92);   // 0x6C key 0 duration
    PushU32BE(buf, 0x93);   // 0x70 key 0 delay

    assert(buf.size() == 0x74);
    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_brs...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterBrs(registry);
        std::any ctx;

        auto synthetic = CreateSyntheticBrs();

        // 1. Parse big-endian sequence data
        auto inStream = std::make_shared<esfa::stream::MemoryStream>(synthetic);
        esfa::binary::Reader reader(inStream);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta meta{"brs", 0, static_cast<uint32_t>(synthetic.size()), "defaultremixseq.brs"};
        auto parsed = registry.Parse("brs", reader, meta, ctx);
        assert(parsed != nullptr);

        // 2. Export native / little-endian
        auto outStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer writer(outStream);
        writer.SetEndianness(esfa::bit::Endianness::Native);
        registry.Export("brs", writer, parsed, ctx);
        writer.Close();

        const auto& exported = outStream->GetBuffer();
        assert(exported.size() == synthetic.size());

        // 3. In-place swap matches export
        auto swapped = synthetic;
        gcesfa::formats::SwapBrsInPlace(swapped.data(), swapped.size());
        assert(swapped == exported);

        // 4. Sequence count and offsets are little-endian
        assert(ReadU32LE(exported, 0x00) == 2);
        assert(ReadU32LE(exported, 0x04) == 0x0C);
        assert(ReadU32LE(exported, 0x08) == 0x40);

        // 5. Sequence 0 header, unknown section, instrument and keys
        assert(ReadU32LE(exported, 0x0C) == 1);
        assert(ReadU32LE(exported, 0x10) == 2);
        assert(ReadU32LE(exported, 0x14) == 0x10);
        assert(ReadU32LE(exported, 0x18) == 0x20);
        assert(ReadU32LE(exported, 0x1C) == 0x00010007);
        assert(ReadU32LE(exported, 0x20) == 0x30);
        assert(ReadU32LE(exported, 0x24) == 0x40);
        assert(ReadU32LE(exported, 0x28) == 0x50);
        assert(ReadU32LE(exported, 0x2C) == 0x60);
        assert(ReadU32LE(exported, 0x30) == 0x31);
        assert(ReadU32LE(exported, 0x34) == 0x41);
        assert(ReadU32LE(exported, 0x38) == 0x51);
        assert(ReadU32LE(exported, 0x3C) == 0x61);

        // 6. Sequence 1 header, unknown section, instruments and keys
        assert(ReadU32LE(exported, 0x40) == 2);
        assert(ReadU32LE(exported, 0x44) == 1);
        assert(ReadU32LE(exported, 0x48) == 0x70);
        assert(ReadU32LE(exported, 0x4C) == 0x00020008);
        assert(ReadU32LE(exported, 0x50) == 0x80);
        assert(ReadU32LE(exported, 0x54) == 0x81);
        assert(ReadU32LE(exported, 0x58) == 0x82);
        assert(ReadU32LE(exported, 0x5C) == 0x83);
        assert(ReadU32LE(exported, 0x60) == 0x00030009);
        assert(ReadU32LE(exported, 0x64) == 0x90);
        assert(ReadU32LE(exported, 0x68) == 0x91);
        assert(ReadU32LE(exported, 0x6C) == 0x92);
        assert(ReadU32LE(exported, 0x70) == 0x93);

        std::cout << "test_brs: passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "test_brs failed: " << e.what() << "\n";
        return 1;
    }
}
