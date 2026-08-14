/**
 * @file test_bca.cpp
 *
 * Test suite for Nintendo J3D BCA full joint animation reader and writer in GCESFA.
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
#include "gcesfa/formats/bca.hpp"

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

std::vector<uint8_t> CreateSyntheticBca()
{
    std::vector<uint8_t> buf;

    // Header (32 bytes)
    PushTagBE(buf, "J3D1");
    PushTagBE(buf, "bca1");
    PushU32BE(buf, 0); // File size placeholder
    PushU32BE(buf, 1); // 1 block: ANF1
    for (int i = 0; i < 16; ++i) {
        PushU8(buf, 0x00);
    }

    // 1. ANF1 Block (size = 64 bytes)
    PushTagBE(buf, "ANF1");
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
        std::cout << "Starting test_bca...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterBca(registry);
        std::any ctx;

        // 1. Test BCA Parsing
        auto syntheticBca = CreateSyntheticBca();
        auto bcaInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBca);
        esfa::binary::Reader bcaReader(bcaInStream);
        bcaReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta bcaMeta{"bca", 0, static_cast<uint32_t>(syntheticBca.size()), "anim.bca"};
        auto parsedBca = registry.Parse("bca", bcaReader, bcaMeta, ctx);
        assert(parsedBca != nullptr);

        auto bca = std::static_pointer_cast<gcesfa::formats::BcaFile>(parsedBca);
        assert(bca->header.magic1 == 0x4A334431); // 'J3D1'
        assert(bca->header.magic2 == 0x62636131); // 'bca1'
        assert(bca->blocks.size() == 1);
        assert(bca->blocks[0].tag == 0x414E4631); // 'ANF1'
        assert(bca->blocks[0].data.size() == 56);

        // 2. Test BCA Export
        auto bcaOutStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer bcaWriter(bcaOutStream);
        bcaWriter.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("bca", bcaWriter, bca, ctx);
        bcaWriter.Close();

        const auto& exportedBcaBytes = bcaOutStream->GetBuffer();
        assert(!exportedBcaBytes.empty());
        assert(exportedBcaBytes.size() % 32 == 0);

        // 3. Test BCA1 format registration
        auto bca1InStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBca);
        esfa::binary::Reader bca1Reader(bca1InStream);
        bca1Reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta bca1Meta{"bca1", 0, static_cast<uint32_t>(syntheticBca.size()), "anim.bca1"};
        auto parsedBca1 = registry.Parse("bca1", bca1Reader, bca1Meta, ctx);
        assert(parsedBca1 != nullptr);

        std::cout << "test_bca: Synthetic BCA tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_bca failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
