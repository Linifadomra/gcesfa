/**
 * @file test_bpk.cpp
 *
 * Test suite for Nintendo J3D BPK material color animation reader and writer in GCESFA.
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
#include "gcesfa/formats/bpk.hpp"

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

std::vector<uint8_t> CreateSyntheticBpk()
{
    std::vector<uint8_t> buf;

    // Header (32 bytes)
    PushTagBE(buf, "J3D1");
    PushTagBE(buf, "bpk1");
    PushU32BE(buf, 0); // File size placeholder
    PushU32BE(buf, 1); // 1 block: PAK1
    for (int i = 0; i < 16; ++i) {
        PushU8(buf, 0x00);
    }

    // 1. PAK1 Block (size = 64 bytes)
    PushTagBE(buf, "PAK1");
    PushU32BE(buf, 64);
    // Payload (56 bytes)
    for (int i = 0; i < 56; ++i) {
        PushU8(buf, static_cast<uint8_t>(i + 4));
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
        std::cout << "Starting test_bpk...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterBpk(registry);
        std::any ctx;

        // 1. Test BPK Parsing
        auto syntheticBpk = CreateSyntheticBpk();
        auto bpkInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBpk);
        esfa::binary::Reader bpkReader(bpkInStream);
        bpkReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta bpkMeta{"bpk", 0, static_cast<uint32_t>(syntheticBpk.size()), "anim.bpk"};
        auto parsedBpk = registry.Parse("bpk", bpkReader, bpkMeta, ctx);
        assert(parsedBpk != nullptr);

        auto bpk = std::static_pointer_cast<gcesfa::formats::BpkFile>(parsedBpk);
        assert(bpk->header.magic1 == 0x4A334431); // 'J3D1'
        assert(bpk->header.magic2 == 0x62706B31); // 'bpk1'
        assert(bpk->blocks.size() == 1);
        assert(bpk->blocks[0].tag == 0x50414B31); // 'PAK1'
        assert(bpk->blocks[0].data.size() == 56);

        // 2. Test BPK Export
        auto bpkOutStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer bpkWriter(bpkOutStream);
        bpkWriter.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("bpk", bpkWriter, bpk, ctx);
        bpkWriter.Close();

        const auto& exportedBpkBytes = bpkOutStream->GetBuffer();
        assert(!exportedBpkBytes.empty());
        assert(exportedBpkBytes.size() % 32 == 0);

        // 3. Test BPK1 format registration
        auto bpk1InStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBpk);
        esfa::binary::Reader bpk1Reader(bpk1InStream);
        bpk1Reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta bpk1Meta{"bpk1", 0, static_cast<uint32_t>(syntheticBpk.size()), "anim.bpk1"};
        auto parsedBpk1 = registry.Parse("bpk1", bpk1Reader, bpk1Meta, ctx);
        assert(parsedBpk1 != nullptr);

        std::cout << "test_bpk: Synthetic BPK tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_bpk failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
