/**
 * @file test_bva.cpp
 *
 * Test suite for Nintendo J3D BVA visibility animation reader and writer in GCESFA.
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
#include "gcesfa/formats/bva.hpp"

namespace {

void PushU8(std::vector<uint8_t>& buf, uint8_t val)
{
    buf.push_back(val);
}

void PushU32BE(std::vector<uint8_t>& buf, uint32_t val)
{
    buf.push_back(static_cast<uint8_t>((val >> 24) & 0xFF));
    buf.push_back(static_cast<uint8_t>((val >> 16) & 0xFF));
    buf.push_back(static_cast<uint8_t>((val >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>(val & 0xFF));
}

void PushTagBE(std::vector<uint8_t>& buf, const char tag[4])
{
    buf.push_back(static_cast<uint8_t>(tag[0]));
    buf.push_back(static_cast<uint8_t>(tag[1]));
    buf.push_back(static_cast<uint8_t>(tag[2]));
    buf.push_back(static_cast<uint8_t>(tag[3]));
}

std::vector<uint8_t> CreateSyntheticBva()
{
    std::vector<uint8_t> buf;

    // Header (32 bytes)
    PushTagBE(buf, "J3D1");
    PushTagBE(buf, "bva1");
    PushU32BE(buf, 0); // File size placeholder
    PushU32BE(buf, 1); // 1 block: VAF1
    for (int i = 0; i < 16; ++i) {
        PushU8(buf, 0x00);
    }

    // 1. VAF1 Block (size = 64 bytes)
    PushTagBE(buf, "VAF1");
    PushU32BE(buf, 64);
    // Payload (56 bytes)
    for (int i = 0; i < 56; ++i) {
        PushU8(buf, static_cast<uint8_t>(i + 1));
    }

    // Fix file size in header (32 + 64 = 96)
    uint32_t totalSize = static_cast<uint32_t>(buf.size());
    buf[8] = static_cast<uint8_t>((totalSize >> 24) & 0xFF);
    buf[9] = static_cast<uint8_t>((totalSize >> 16) & 0xFF);
    buf[10] = static_cast<uint8_t>((totalSize >> 8) & 0xFF);
    buf[11] = static_cast<uint8_t>(totalSize & 0xFF);

    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_bva...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterBva(registry);
        std::any ctx;

        // 1. Test BVA Parsing
        auto syntheticBva = CreateSyntheticBva();
        auto bvaInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBva);
        esfa::binary::Reader bvaReader(bvaInStream);
        bvaReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta bvaMeta{"bva", 0, static_cast<uint32_t>(syntheticBva.size()), "anim.bva"};
        auto parsedBva = registry.Parse("bva", bvaReader, bvaMeta, ctx);
        assert(parsedBva != nullptr);

        auto bva = std::static_pointer_cast<gcesfa::formats::BvaFile>(parsedBva);
        assert(bva->header.magic1 == 0x4A334431); // 'J3D1'
        assert(bva->header.magic2 == 0x62766131); // 'bva1'
        assert(bva->blocks.size() == 1);
        assert(bva->blocks[0].tag == 0x56414631); // 'VAF1'
        assert(bva->blocks[0].data.size() == 56);

        // 2. Test BVA Export
        auto bvaOutStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer bvaWriter(bvaOutStream);
        bvaWriter.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("bva", bvaWriter, bva, ctx);
        bvaWriter.Close();

        const auto& exportedBvaBytes = bvaOutStream->GetBuffer();
        assert(!exportedBvaBytes.empty());
        assert(exportedBvaBytes.size() % 32 == 0);

        // 3. Test BVA1 format registration
        auto bva1InStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBva);
        esfa::binary::Reader bva1Reader(bva1InStream);
        bva1Reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta bva1Meta{"bva1", 0, static_cast<uint32_t>(syntheticBva.size()), "anim.bva1"};
        auto parsedBva1 = registry.Parse("bva1", bva1Reader, bva1Meta, ctx);
        assert(parsedBva1 != nullptr);

        std::cout << "test_bva: Synthetic BVA tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_bva failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
