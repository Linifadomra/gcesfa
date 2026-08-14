/**
 * @file test_dzs.cpp
 *
 * Test suite for Nintendo DZS and DZR stage/room layout reader and writer in GCESFA.
 */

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
#include "gcesfa/formats/dzs.hpp"

namespace {

void PushU8(std::vector<uint8_t>& buf, uint8_t val)
{
    buf.push_back(val);
}

void PushU16BE(std::vector<uint8_t>& buf, uint16_t val)
{
    buf.push_back(static_cast<uint8_t>((val >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>(val & 0xFF));
}

void PushU32BE(std::vector<uint8_t>& buf, uint32_t val)
{
    buf.push_back(static_cast<uint8_t>((val >> 24) & 0xFF));
    buf.push_back(static_cast<uint8_t>((val >> 16) & 0xFF));
    buf.push_back(static_cast<uint8_t>((val >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>(val & 0xFF));
}

void PushFloatBE(std::vector<uint8_t>& buf, float val)
{
    uint32_t raw = 0;
    std::memcpy(&raw, &val, sizeof(float));
    PushU32BE(buf, raw);
}

std::vector<uint8_t> CreateSyntheticDzs()
{
    std::vector<uint8_t> buf;

    // Header: 4 chunks (STAG, ACTR, PLYR, SCLS)
    uint32_t chunkCount = 4;
    PushU32BE(buf, chunkCount);

    uint32_t headerTableSize = 4 + chunkCount * 12; // 52 bytes
    uint32_t firstPayloadOffset = 52;
    if (firstPayloadOffset % 4 != 0) {
        firstPayloadOffset += (4 - (firstPayloadOffset % 4));
    }

    // Chunk 0: 'STAG' (1 entry, 0x3C = 60 bytes)
    uint32_t stagOffset = firstPayloadOffset;
    uint32_t stagSize = 60;

    // Chunk 1: 'ACTR' (2 entries, 2 * 0x20 = 64 bytes)
    uint32_t actrOffset = stagOffset + stagSize;
    uint32_t actrSize = 64;

    // Chunk 2: 'PLYR' (1 entry, 0x20 = 32 bytes)
    uint32_t plyrOffset = actrOffset + actrSize;
    uint32_t plyrSize = 32;

    // Chunk 3: 'SCLS' (2 entries, 2 * 0x0D = 26 bytes -> padded to 28 bytes)
    uint32_t sclsOffset = plyrOffset + plyrSize;
    uint32_t sclsSize = 28;

    // Write chunk table
    PushU32BE(buf, 0x53544147); // 'STAG'
    PushU32BE(buf, 1);
    PushU32BE(buf, stagOffset);

    PushU32BE(buf, 0x41435452); // 'ACTR'
    PushU32BE(buf, 2);
    PushU32BE(buf, actrOffset);

    PushU32BE(buf, 0x504C5952); // 'PLYR'
    PushU32BE(buf, 1);
    PushU32BE(buf, plyrOffset);

    PushU32BE(buf, 0x53434C53); // 'SCLS'
    PushU32BE(buf, 2);
    PushU32BE(buf, sclsOffset);

    // Pad to first payload offset
    while (buf.size() < stagOffset) {
        PushU8(buf, 0);
    }

    // Write STAG payload (60 bytes)
    PushFloatBE(buf, 10.0f);  // mNear
    PushFloatBE(buf, 5000.0f); // mFar
    PushU8(buf, 1);           // mCameraType
    PushU8(buf, 0);           // field_0x09
    PushU16BE(buf, 0x1234);   // field_0x0a
    PushU32BE(buf, 0x00000001); // field_0x0c
    PushU32BE(buf, 0x00000002); // field_0x10
    for (int i = 0; i < 6; ++i) PushU8(buf, 0);
    PushU16BE(buf, 100);      // mGapLevel
    PushU16BE(buf, 200);      // mRangeUp
    PushU16BE(buf, 300);      // mRangeDown
    PushFloatBE(buf, 1.5f);   // field_0x20
    PushFloatBE(buf, 2.5f);   // field_0x24
    PushU8(buf, 5);           // mMsgGroup
    PushU8(buf, 0);           // pad
    PushU16BE(buf, 42);       // mStageTitleNo
    for (int i = 0; i < 16; ++i) PushU8(buf, static_cast<uint8_t>(i));

    // Write ACTR payload (2 * 32 bytes = 64 bytes)
    // Actor 1: "d_a_tag"
    const char* act1Name = "d_a_tag\0";
    for (int i = 0; i < 8; ++i) PushU8(buf, static_cast<uint8_t>(act1Name[i]));
    PushU32BE(buf, 0xFFFFFFFF); // parameters
    PushFloatBE(buf, 100.0f);  // pos x
    PushFloatBE(buf, 200.0f);  // pos y
    PushFloatBE(buf, 300.0f);  // pos z
    PushU16BE(buf, 0);         // rot x
    PushU16BE(buf, 180);       // rot y
    PushU16BE(buf, 0);         // rot z
    PushU16BE(buf, 1);         // enemy number / setID

    // Actor 2: "d_a_npc"
    const char* act2Name = "d_a_npc\0";
    for (int i = 0; i < 8; ++i) PushU8(buf, static_cast<uint8_t>(act2Name[i]));
    PushU32BE(buf, 0x12345678); // parameters
    PushFloatBE(buf, -50.0f);  // pos x
    PushFloatBE(buf, 0.0f);    // pos y
    PushFloatBE(buf, 75.0f);   // pos z
    PushU16BE(buf, 10);        // rot x
    PushU16BE(buf, 20);        // rot y
    PushU16BE(buf, 30);        // rot z
    PushU16BE(buf, 2);         // enemy number / setID

    // Write PLYR payload (32 bytes)
    const char* plyrName = "Link\0\0\0\0";
    for (int i = 0; i < 8; ++i) PushU8(buf, static_cast<uint8_t>(plyrName[i]));
    PushU32BE(buf, 0x00000000);
    PushFloatBE(buf, 0.0f);
    PushFloatBE(buf, 10.0f);
    PushFloatBE(buf, 0.0f);
    PushU16BE(buf, 0);
    PushU16BE(buf, 90);
    PushU16BE(buf, 0);
    PushU16BE(buf, 0);

    // Write SCLS payload (2 * 13 bytes = 26 bytes + 2 pad bytes = 28 bytes)
    const char* scls1Stage = "F_SP108\0";
    for (int i = 0; i < 8; ++i) PushU8(buf, static_cast<uint8_t>(scls1Stage[i]));
    PushU8(buf, 0);  // mStart
    PushU8(buf, 1);  // mRoom
    PushU8(buf, 2);  // field_0xa
    PushU8(buf, 3);  // field_0xb
    PushU8(buf, 4);  // mWipe

    const char* scls2Stage = "D_MN01\0\0";
    for (int i = 0; i < 8; ++i) PushU8(buf, static_cast<uint8_t>(scls2Stage[i]));
    PushU8(buf, 1);  // mStart
    PushU8(buf, 2);  // mRoom
    PushU8(buf, 0);  // field_0xa
    PushU8(buf, 0);  // field_0xb
    PushU8(buf, 5);  // mWipe

    while (buf.size() < (sclsOffset + sclsSize)) {
        PushU8(buf, 0);
    }

    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_dzs...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterDzs(registry);

        // 1. Test DZS Parsing
        auto syntheticData = CreateSyntheticDzs();
        auto inStream = std::make_shared<esfa::stream::MemoryStream>(syntheticData);
        esfa::binary::Reader reader(inStream);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta meta{"dzs", 0, static_cast<uint32_t>(syntheticData.size()), "test.dzs"};
        std::any ctx;

        auto parsed = registry.Parse("dzs", reader, meta, ctx);
        assert(parsed != nullptr);

        auto dzs = std::static_pointer_cast<gcesfa::formats::DzsFile>(parsed);
        assert(dzs->chunkCount == 4);
        assert(dzs->chunks.size() == 4);

        // Verify STAG
        assert(dzs->chunks[0].tag == 0x53544147); // 'STAG'
        assert(dzs->chunks[0].entryCount == 1);
        assert(dzs->chunks[0].data.size() == 60);
        assert(dzs->chunks[0].kind == gcesfa::formats::DzsChunkKind::Stag);
        assert(dzs->chunks[0].stagEntries.size() == 1);
        assert(dzs->chunks[0].stagEntries[0].near_ == 10.0f);
        assert(dzs->chunks[0].stagEntries[0].far_ == 5000.0f);
        assert(dzs->chunks[0].stagEntries[0].cameraType == 1);
        assert(dzs->chunks[0].stagEntries[0].stageFlags == 0);
        assert(dzs->chunks[0].stagEntries[0].stageOptions == 0x1234);
        assert(dzs->chunks[0].stagEntries[0].stageParams == 0x00000001);
        assert(dzs->chunks[0].stagEntries[0].stageParams2 == 0x00000002);
        assert(dzs->chunks[0].stagEntries[0].gapLevel == 100);
        assert(dzs->chunks[0].stagEntries[0].rangeUp == 200);
        assert(dzs->chunks[0].stagEntries[0].rangeDown == 300);
        assert(dzs->chunks[0].stagEntries[0].field_0x20 == 1.5f);
        assert(dzs->chunks[0].stagEntries[0].field_0x24 == 2.5f);
        assert(dzs->chunks[0].stagEntries[0].msgGroup == 5);
        assert(dzs->chunks[0].stagEntries[0].stageTitleNo == 42);

        // Verify ACTR
        assert(dzs->chunks[1].tag == 0x41435452); // 'ACTR'
        assert(dzs->chunks[1].entryCount == 2);
        assert(dzs->chunks[1].data.size() == 64);
        assert(dzs->chunks[1].kind == gcesfa::formats::DzsChunkKind::Generic);
        assert(std::memcmp(dzs->chunks[1].data.data(), "d_a_tag\0", 8) == 0);
        assert(std::memcmp(dzs->chunks[1].data.data() + 32, "d_a_npc\0", 8) == 0);

        // Verify PLYR
        assert(dzs->chunks[2].tag == 0x504C5952); // 'PLYR'
        assert(dzs->chunks[2].entryCount == 1);
        assert(dzs->chunks[2].data.size() == 32);
        assert(dzs->chunks[2].kind == gcesfa::formats::DzsChunkKind::Generic);

        // Verify SCLS
        assert(dzs->chunks[3].tag == 0x53434C53); // 'SCLS'
        assert(dzs->chunks[3].entryCount == 2);
        assert(dzs->chunks[3].data.size() == 28);
        assert(dzs->chunks[3].kind == gcesfa::formats::DzsChunkKind::Scls);
        assert(dzs->chunks[3].sclsEntries.size() == 2);
        assert(std::memcmp(dzs->chunks[3].sclsEntries[0].stage, "F_SP108\0", 8) == 0);
        assert(dzs->chunks[3].sclsEntries[0].start == 0);
        assert(dzs->chunks[3].sclsEntries[0].room == 1);
        assert(dzs->chunks[3].sclsEntries[0].timeHigh == 2);
        assert(dzs->chunks[3].sclsEntries[0].sceneOptions == 3);
        assert(dzs->chunks[3].sclsEntries[0].wipe == 4);
        assert(std::memcmp(dzs->chunks[3].sclsEntries[1].stage, "D_MN01\0\0", 8) == 0);

        // 2. Test DZS Export
        auto outStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer writer(outStream);
        writer.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("dzs", writer, dzs, ctx);
        writer.Close();

        const auto& exportedBytes = outStream->GetBuffer();
        assert(!exportedBytes.empty());
        assert(exportedBytes.size() % 4 == 0);

        // 3. Test DZR format registration
        auto dzrInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticData);
        esfa::binary::Reader dzrReader(dzrInStream);
        dzrReader.SetEndianness(esfa::bit::Endianness::Big);
        esfa::interface::AssetMeta dzrMeta{"dzr", 0, static_cast<uint32_t>(syntheticData.size()), "room0.dzr"};

        auto parsedDzr = registry.Parse("dzr", dzrReader, dzrMeta, ctx);
        assert(parsedDzr != nullptr);
        auto dzr = std::static_pointer_cast<gcesfa::formats::DzsFile>(parsedDzr);
        assert(dzr->chunks.size() == 4);

        std::cout << "test_dzs: Synthetic DZS/DZR tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_dzs failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
