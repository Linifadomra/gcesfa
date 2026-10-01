/**
 * @file test_bas.cpp
 *
 * Test suite for BAS sound animation reader/writer.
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
#include "gcesfa/formats/audio/bas.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;

std::vector<uint8_t> CreateSyntheticBas()
{
    std::vector<uint8_t> buf;

    PushU16BE(buf, 2);       // numSounds
    PushU16BE(buf, 0);       // padding
    PushU32BE(buf, 0);       // control

    // Sound 0
    PushU32BE(buf, 0x20000001);
    PushFloatBE(buf, 1.5f);
    PushFloatBE(buf, 2.5f);
    PushFloatBE(buf, 1.0f);
    PushU32BE(buf, 0x00000084);
    for (int i = 0; i < 8; ++i) {
        PushU8(buf, static_cast<uint8_t>(0x10 + i));
    }
    PushU32BE(buf, 0xAABBCCDD);

    // Sound 1
    PushU32BE(buf, 0x20000002);
    PushFloatBE(buf, 10.0f);
    PushFloatBE(buf, 11.0f);
    PushFloatBE(buf, 0.5f);
    PushU32BE(buf, 0x00000001);
    for (int i = 0; i < 8; ++i) {
        PushU8(buf, static_cast<uint8_t>(0x20 + i));
    }
    PushU32BE(buf, 0x11223344);

    assert(buf.size() == gcesfa::formats::kBasHeaderSize + 2 * gcesfa::formats::kBasSoundSize);
    return buf;
}

uint16_t ReadU16LE(const uint8_t* p)
{
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

uint32_t ReadU32LE(const uint8_t* p)
{
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

float ReadF32LE(const uint8_t* p)
{
    const uint32_t bits = ReadU32LE(p);
    float value = 0.0f;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_bas...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterBas(registry);
        std::any ctx;

        auto synthetic = CreateSyntheticBas();

        // 1. Parse big-endian BAS
        auto inStream = std::make_shared<esfa::stream::MemoryStream>(synthetic);
        esfa::binary::Reader reader(inStream);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta meta{
            "bas", 0, static_cast<uint32_t>(synthetic.size()), "wait.bas"};
        auto parsed = registry.Parse("bas", reader, meta, ctx);
        assert(parsed != nullptr);

        auto bas = std::static_pointer_cast<gcesfa::formats::BasFile>(parsed);
        assert(bas->numSounds == 2);
        assert(bas->control == 0);
        assert(bas->sounds.size() == 2);
        assert(bas->sounds[0].soundId == 0x20000001);
        assert(bas->sounds[0].noteOnTime == 1.5f);
        assert(bas->sounds[0].noteOffTime == 2.5f);
        assert(bas->sounds[0].basePitch == 1.0f);
        assert(bas->sounds[0].flags == 0x00000084);
        assert(bas->sounds[0].params[0] == 0x10);
        assert(bas->sounds[0].reserved == 0xAABBCCDD);
        assert(bas->sounds[1].soundId == 0x20000002);

        // 2. Export native / little-endian
        auto outStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer writer(outStream);
        writer.SetEndianness(esfa::bit::Endianness::Native);
        registry.Export("bas", writer, bas, ctx);
        writer.Close();

        const auto& exported = outStream->GetBuffer();
        assert(exported.size() == synthetic.size());
        assert(ReadU16LE(exported.data()) == 2);
        assert(ReadU32LE(exported.data() + 4) == 0);
        assert(ReadU32LE(exported.data() + 8) == 0x20000001);
        assert(ReadF32LE(exported.data() + 12) == 1.5f);
        assert(exported[0x14] == 0x10);  // first param byte unchanged

        // 3. In-place swap matches export
        auto swapped = synthetic;
        gcesfa::formats::SwapBasInPlace(swapped.data(), swapped.size());
        assert(swapped == exported);

        std::cout << "test_bas: passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "test_bas failed: " << e.what() << "\n";
        return 1;
    }
}
