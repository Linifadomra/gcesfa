/**
 * @file test_aaf.cpp
 *
 * Test suite for the JAudio init data (.aaf) reader and writer.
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
#include "gcesfa/formats/audio/aaf.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;

// Word indices of the synthetic tag stream, see CreateSyntheticAaf.
constexpr uint32_t kSyntheticStreamWords = 23;

std::vector<uint8_t> CreateSyntheticAaf()
{
    std::vector<uint32_t> stream(kSyntheticStreamWords, 0);
    std::vector<uint8_t> payload;

    // BST pointer target.
    const uint32_t relBst = static_cast<uint32_t>(payload.size());
    for (int i = 0; i < 0x10; ++i) {
        PushU8(payload, 0x11);
    }

    // IBNK pointer table target.
    const uint32_t relIbnk = static_cast<uint32_t>(payload.size());
    for (int i = 0; i < 0x10; ++i) {
        PushU8(payload, 0x22);
    }

    // WSYS pointer table target.
    const uint32_t relWsys = static_cast<uint32_t>(payload.size());
    for (int i = 0; i < 0x10; ++i) {
        PushU8(payload, 0x33);
    }

    // Sound scene table (tag 6): one scene at offset 0x08.
    const uint32_t relScene = static_cast<uint32_t>(payload.size());
    PushU32BE(payload, 1);    // sceneCount
    PushU32BE(payload, 0x08); // sceneOffsets[0]
    for (int i = 0; i < 8; ++i) {
        PushU8(payload, 0x44);
    }

    // DSP FX scene blob (tag 7).
    const uint32_t relFx = static_cast<uint32_t>(payload.size());
    PushU32BE(payload, 1);    // mSceneMax
    PushU32BE(payload, 0x30); // mBufferMax1
    PushU32BE(payload, 0x30); // mBufferMax2
    PushU32BE(payload, 0x30); // mBufferMax3
    PushU32BE(payload, 0x30); // mBufferMax4
    PushU32BE(payload, 0x18); // mSceneOffsets[0]
    for (int i = 0; i < 0x80; ++i) {
        PushU8(payload, 0x55);
    }

    const uint32_t streamEnd = static_cast<uint32_t>(stream.size()) * 4u;
    const auto absolute = [streamEnd](uint32_t relative) { return streamEnd + relative; };

    // Tag 1: BST pointer.
    stream[0] = 1;
    stream[1] = absolute(relBst);
    stream[2] = 0x10;
    stream[3] = 0;

    // Tag 2: inline IBNK pointer table, terminated by a zero offset.
    stream[4] = 2;
    stream[5] = absolute(relIbnk);
    stream[6] = 0x10;
    stream[7] = 0;
    stream[8] = 0;

    // Tag 3: inline WSYS pointer table, terminated by a zero offset.
    stream[9] = 3;
    stream[10] = absolute(relWsys);
    stream[11] = 0x10;
    stream[12] = 0;
    stream[13] = 0;

    // Tag 6: sound scene table.
    stream[14] = 6;
    stream[15] = absolute(relScene);
    stream[16] = 0x10;
    stream[17] = 0;

    // Tag 7: DSP FX scene blob.
    stream[18] = 7;
    stream[19] = absolute(relFx);
    stream[20] = 0x98;
    stream[21] = 0;

    // Tag 0: end of stream.
    stream[22] = 0;

    std::vector<uint8_t> buf;
    for (uint32_t word : stream) {
        PushU32BE(buf, word);
    }
    PushBytes(buf, payload.data(), payload.size());
    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_aaf...\n";

        const auto syntheticAaf = CreateSyntheticAaf();

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterAaf(registry);
        std::any ctx;

        const auto parseAaf = [&](const std::vector<uint8_t>& bytes,
                                  esfa::bit::Endianness srcEndian) {
            auto inStream = std::make_shared<esfa::stream::MemoryStream>(bytes);
            esfa::binary::Reader reader(inStream);
            reader.SetEndianness(srcEndian);

            esfa::interface::AssetMeta meta{
                "aaf", 0, static_cast<uint32_t>(bytes.size()), "test.aaf"};
            return registry.Parse("aaf", reader, meta, ctx);
        };

        const auto exportAaf = [&](std::shared_ptr<esfa::interface::ParsedAsset> asset,
                                   esfa::bit::Endianness dstEndian) {
            auto outStream = std::make_shared<esfa::stream::MemoryStream>();
            esfa::binary::Writer writer(outStream);
            writer.SetEndianness(dstEndian);

            registry.Export("aaf", writer, asset, ctx);
            writer.Close();
            return outStream->GetBuffer();
        };

        // 1. Parse the big-endian file into the structured model.
        auto parsedBigEndian = parseAaf(syntheticAaf, esfa::bit::Endianness::Big);
        assert(parsedBigEndian != nullptr);

        const auto aaf = std::static_pointer_cast<gcesfa::formats::AafFile>(parsedBigEndian);
        assert(aaf->records.size() == 6);
        assert(aaf->records[0].tag == gcesfa::formats::AafTag_Bst);
        assert(aaf->records[0].pointer.size == 0x10u);
        assert(aaf->records[1].tag == gcesfa::formats::AafTag_IbnkTable);
        assert(aaf->records[1].table.size() == 1);
        assert(aaf->records[1].table[0].size == 0x10u);
        assert(aaf->records[2].tag == gcesfa::formats::AafTag_WsysTable);
        assert(aaf->records[2].table.size() == 1);
        assert(aaf->records[3].tag == gcesfa::formats::AafTag_SoundScene);
        assert(aaf->records[3].pointer.size == 0x10u);
        assert(aaf->records[4].tag == gcesfa::formats::AafTag_FxScene);
        assert(aaf->records[4].pointer.size == 0x98u);
        assert(aaf->records[5].tag == gcesfa::formats::AafTag_End);
        assert(aaf->streamSize == kSyntheticStreamWords * 4u);
        assert(aaf->payload.size() == syntheticAaf.size() - aaf->streamSize);

        // 2. Big-endian export must reproduce the input byte for byte.
        const auto exportedBigEndian = exportAaf(parsedBigEndian, esfa::bit::Endianness::Big);
        assert(exportedBigEndian.size() == syntheticAaf.size());
        assert(std::memcmp(exportedBigEndian.data(), syntheticAaf.data(), syntheticAaf.size()) == 0);

        // 3. Native export then a Native parse/export back to Big is lossless.
        const auto exportedNative = exportAaf(parsedBigEndian, esfa::bit::Endianness::Native);
        assert(exportedNative.size() == syntheticAaf.size());

        auto parsedNative = parseAaf(exportedNative, esfa::bit::Endianness::Native);
        auto aafNative = std::static_pointer_cast<gcesfa::formats::AafFile>(parsedNative);
        assert(aafNative->records.size() == aaf->records.size());
        assert(aafNative->streamSize == aaf->streamSize);

        const auto reExportedBigEndian = exportAaf(parsedNative, esfa::bit::Endianness::Big);
        assert(reExportedBigEndian.size() == syntheticAaf.size());
        assert(std::memcmp(reExportedBigEndian.data(), syntheticAaf.data(), syntheticAaf.size()) == 0);

        std::cout << "test_aaf: Synthetic AAF tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_aaf failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
