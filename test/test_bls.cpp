/**
 * @file test_bls.cpp
 *
 * Test suite for Nintendo J3D BLS cluster deformation reader and writer in GCESFA.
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
#include "gcesfa/formats/bls.hpp"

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

std::vector<uint8_t> CreateSyntheticBls()
{
    std::vector<uint8_t> buf;

    // Header (32 bytes)
    PushTagBE(buf, "J3D1");
    PushTagBE(buf, "bls1");
    PushU32BE(buf, 0); // File size placeholder
    PushU32BE(buf, 1); // 1 block: CLS1
    for (int i = 0; i < 16; ++i) {
        PushU8(buf, 0x00);
    }

    // 1. CLS1 Block (size = 64 bytes)
    PushTagBE(buf, "CLS1");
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
        std::cout << "Starting test_bls...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterBls(registry);
        std::any ctx;

        // 1. Test BLS Parsing
        auto syntheticBls = CreateSyntheticBls();
        auto blsInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBls);
        esfa::binary::Reader blsReader(blsInStream);
        blsReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta blsMeta{"bls", 0, static_cast<uint32_t>(syntheticBls.size()), "model.bls"};
        auto parsedBls = registry.Parse("bls", blsReader, blsMeta, ctx);
        assert(parsedBls != nullptr);

        auto bls = std::static_pointer_cast<gcesfa::formats::BlsFile>(parsedBls);
        assert(bls->header.magic1 == 0x4A334431); // 'J3D1'
        assert(bls->header.magic2 == 0x626C7331); // 'bls1'
        assert(bls->blocks.size() == 1);
        assert(bls->blocks[0].tag == 0x434C5331); // 'CLS1'
        assert(bls->blocks[0].data.size() == 56);

        // 2. Test BLS Export
        auto blsOutStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer blsWriter(blsOutStream);
        blsWriter.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("bls", blsWriter, bls, ctx);
        blsWriter.Close();

        const auto& exportedBlsBytes = blsOutStream->GetBuffer();
        assert(!exportedBlsBytes.empty());
        assert(exportedBlsBytes.size() % 32 == 0);

        // 3. Test BLS1 format registration
        auto bls1InStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBls);
        esfa::binary::Reader bls1Reader(bls1InStream);
        bls1Reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta bls1Meta{"bls1", 0, static_cast<uint32_t>(syntheticBls.size()), "model.bls1"};
        auto parsedBls1 = registry.Parse("bls1", bls1Reader, bls1Meta, ctx);
        assert(parsedBls1 != nullptr);

        std::cout << "test_bls: Synthetic BLS tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_bls failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
