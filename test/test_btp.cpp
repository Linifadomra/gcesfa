/**
 * @file test_btp.cpp
 *
 * Test suite for Nintendo J3D BTP texture pattern animation reader and writer in GCESFA.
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
#include "gcesfa/formats/btp.hpp"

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

std::vector<uint8_t> CreateSyntheticBtp()
{
    std::vector<uint8_t> buf;

    // Header (32 bytes)
    PushTagBE(buf, "J3D1");
    PushTagBE(buf, "btp1");
    PushU32BE(buf, 0); // File size placeholder
    PushU32BE(buf, 1); // 1 block: TPT1
    for (int i = 0; i < 16; ++i) {
        PushU8(buf, 0x00);
    }

    // 1. TPT1 Block (size = 64 bytes)
    PushTagBE(buf, "TPT1");
    PushU32BE(buf, 64);
    // Payload (56 bytes)
    for (int i = 0; i < 56; ++i) {
        PushU8(buf, static_cast<uint8_t>(i + 7));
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
        std::cout << "Starting test_btp...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterBtp(registry);
        std::any ctx;

        // 1. Test BTP Parsing
        auto syntheticBtp = CreateSyntheticBtp();
        auto btpInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBtp);
        esfa::binary::Reader btpReader(btpInStream);
        btpReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta btpMeta{"btp", 0, static_cast<uint32_t>(syntheticBtp.size()), "anim.btp"};
        auto parsedBtp = registry.Parse("btp", btpReader, btpMeta, ctx);
        assert(parsedBtp != nullptr);

        auto btp = std::static_pointer_cast<gcesfa::formats::BtpFile>(parsedBtp);
        assert(btp->header.magic1 == 0x4A334431); // 'J3D1'
        assert(btp->header.magic2 == 0x62747031); // 'btp1'
        assert(btp->blocks.size() == 1);
        assert(btp->blocks[0].tag == 0x54505431); // 'TPT1'
        assert(btp->blocks[0].data.size() == 56);

        // 2. Test BTP Export
        auto btpOutStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer btpWriter(btpOutStream);
        btpWriter.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("btp", btpWriter, btp, ctx);
        btpWriter.Close();

        const auto& exportedBtpBytes = btpOutStream->GetBuffer();
        assert(!exportedBtpBytes.empty());
        assert(exportedBtpBytes.size() % 32 == 0);

        // 3. Test BTP1 format registration
        auto btp1InStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBtp);
        esfa::binary::Reader btp1Reader(btp1InStream);
        btp1Reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta btp1Meta{"btp1", 0, static_cast<uint32_t>(syntheticBtp.size()), "anim.btp1"};
        auto parsedBtp1 = registry.Parse("btp1", btp1Reader, btp1Meta, ctx);
        assert(parsedBtp1 != nullptr);

        std::cout << "test_btp: Synthetic BTP tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_btp failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
