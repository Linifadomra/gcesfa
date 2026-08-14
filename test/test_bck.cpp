/**
 * @file test_bck.cpp
 *
 * Test suite for Nintendo J3D BCK joint transformation animation reader and writer in GCESFA.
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
#include "gcesfa/formats/bck.hpp"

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

std::vector<uint8_t> CreateSyntheticBck()
{
    std::vector<uint8_t> buf;

    // Header (32 bytes)
    PushTagBE(buf, "J3D1");
    PushTagBE(buf, "bck1");
    PushU32BE(buf, 0); // File size placeholder
    PushU32BE(buf, 1); // 1 block: ANK1
    for (int i = 0; i < 16; ++i) {
        PushU8(buf, 0xFF);
    }

    // 1. ANK1 Block (size = 64 bytes)
    PushTagBE(buf, "ANK1");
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
        std::cout << "Starting test_bck...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterBck(registry);
        std::any ctx;

        // 1. Test BCK Parsing
        auto syntheticBck = CreateSyntheticBck();
        auto bckInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBck);
        esfa::binary::Reader bckReader(bckInStream);
        bckReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta bckMeta{"bck", 0, static_cast<uint32_t>(syntheticBck.size()), "anim.bck"};
        auto parsedBck = registry.Parse("bck", bckReader, bckMeta, ctx);
        assert(parsedBck != nullptr);

        auto bck = std::static_pointer_cast<gcesfa::formats::BckFile>(parsedBck);
        assert(bck->header.magic1 == 0x4A334431); // 'J3D1'
        assert(bck->header.magic2 == 0x62636B31); // 'bck1'
        assert(bck->blocks.size() == 1);
        assert(bck->blocks[0].tag == 0x414E4B31); // 'ANK1'
        assert(bck->blocks[0].data.size() == 56);

        // 2. Test BCK Export
        auto bckOutStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer bckWriter(bckOutStream);
        bckWriter.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("bck", bckWriter, bck, ctx);
        bckWriter.Close();

        const auto& exportedBckBytes = bckOutStream->GetBuffer();
        assert(!exportedBckBytes.empty());
        assert(exportedBckBytes.size() % 32 == 0);

        // 3. Test BCK1 format registration
        auto bck1InStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBck);
        esfa::binary::Reader bck1Reader(bck1InStream);
        bck1Reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta bck1Meta{"bck1", 0, static_cast<uint32_t>(syntheticBck.size()), "anim.bck1"};
        auto parsedBck1 = registry.Parse("bck1", bck1Reader, bck1Meta, ctx);
        assert(parsedBck1 != nullptr);

        std::cout << "test_bck: Synthetic BCK tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_bck failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
