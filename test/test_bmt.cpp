/**
 * @file test_bmt.cpp
 *
 * Test suite for the BMT melody table reader/writer.
 */

#include <any>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "gcesfa/formats/audio/bmt.hpp"
#include "gcesfa/formats/j3d/bmd.hpp"
#include "gcesfa/utils/magic_utils.hpp"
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

void PushString(std::vector<uint8_t>& buf, const std::string& text)
{
    for (char c : text) {
        PushU8(buf, static_cast<uint8_t>(c));
    }
    PushU8(buf, 0);
}

std::vector<uint8_t> CreateSyntheticBmt()
{
    std::vector<uint8_t> buf;

    PushU32BE(buf, 2);     // 0x00 melody count
    PushU32BE(buf, 0x10);  // 0x04 offset to melody information
    PushU32BE(buf, 0x20);  // 0x08 offset to melody names
    PushU32BE(buf, 0);     // 0x0C padding

    // Melody information 0 (0x10).
    PushU8(buf, 0x64);
    PushU8(buf, 0x64);
    PushU8(buf, 0x40);
    PushU8(buf, 0x00);
    PushU16BE(buf, 0x001E);
    PushU8(buf, 0x00);
    PushU8(buf, 0x00);

    // Melody information 1 (0x18).
    PushU8(buf, 0x64);
    PushU8(buf, 0x64);
    PushU8(buf, 0x40);
    PushU8(buf, 0x0A);
    PushU16BE(buf, 0x003C);
    PushU8(buf, 0x00);
    PushU8(buf, 0x00);

    // Melody name offsets (0x20).
    PushU32BE(buf, 0x28);
    PushU32BE(buf, 0x33);

    // Melody names (0x28).
    PushString(buf, "ME_TEST_01"); // 0x28, 11 bytes
    PushString(buf, "ME_MAGIC");   // 0x33, 9 bytes

    assert(buf.size() == 0x3C);
    return buf;
}

std::vector<uint8_t> CreateSyntheticJ3dHeader()
{
    std::vector<uint8_t> buf;
    PushTagBE(buf, "J3D2");
    PushTagBE(buf, "bmt3");
    PushU32BE(buf, 0x20);
    PushU32BE(buf, 1);
    for (int i = 0; i < 16; ++i) PushU8(buf, 0);
    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_bmt...\n";

        // 1. The magic check tells the two bmt formats apart
        auto chords = CreateSyntheticBmt();
        auto j3d = CreateSyntheticJ3dHeader();
        assert(!gcesfa::utils::HasMagic(chords.data(), chords.size(), "J3D2", 4));
        assert(gcesfa::utils::HasMagic(j3d.data(), j3d.size(), "J3D2", 4));

        // 2. Registry routes a magic-less bmt through the melody table swap
        esfa::interface::Registry registry;
        gcesfa::formats::RegisterBmd(registry);
        std::any ctx;

        auto inStream = std::make_shared<esfa::stream::MemoryStream>(chords);
        esfa::binary::Reader reader(inStream);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta meta{"bmt", 0, static_cast<uint32_t>(chords.size()), "metable.bmt"};
        auto parsed = registry.Parse("bmt", reader, meta, ctx);
        assert(parsed != nullptr);

        auto outStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer writer(outStream);
        writer.SetEndianness(esfa::bit::Endianness::Native);
        registry.Export("bmt", writer, parsed, ctx);
        writer.Close();

        const auto& exported = outStream->GetBuffer();
        assert(exported.size() == chords.size());

        // 3. In-place swap matches export
        auto swapped = chords;
        gcesfa::formats::SwapBmtInPlace(swapped.data(), swapped.size());
        assert(swapped == exported);

        // 4. Header scalars are little-endian
        assert(ReadU32LE(exported, 0x00) == 2);
        assert(ReadU32LE(exported, 0x04) == 0x10);
        assert(ReadU32LE(exported, 0x08) == 0x20);

        // 5. Melody information words are little-endian
        assert(ReadU16LE(exported, 0x14) == 0x001E);
        assert(ReadU16LE(exported, 0x1C) == 0x003C);

        // 6. Melody name offsets are little-endian
        assert(ReadU32LE(exported, 0x20) == 0x28);
        assert(ReadU32LE(exported, 0x24) == 0x33);

        // 7. Melody names are plain strings and stay as they are
        assert(std::memcmp(exported.data() + 0x28, "ME_TEST_01", 10) == 0);
        assert(std::memcmp(exported.data() + 0x33, "ME_MAGIC", 8) == 0);

        std::cout << "test_bmt: passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "test_bmt failed: " << e.what() << "\n";
        return 1;
    }
}
