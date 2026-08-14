/**
 * @file test_bmd.cpp
 *
 * Test suite for Nintendo J3D BMD and BDL 3D model reader and writer in GCESFA.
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
#include "gcesfa/formats/bmd.hpp"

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

std::vector<uint8_t> CreateSyntheticBmd()
{
    std::vector<uint8_t> buf;

    // Header (32 bytes)
    PushTagBE(buf, "J3D2");
    PushTagBE(buf, "bmd3");
    PushU32BE(buf, 0); // File size placeholder
    PushU32BE(buf, 3); // 3 blocks: INF1, VTX1, TEX1
    for (int i = 0; i < 16; ++i) {
        PushU8(buf, 0xFF);
    }

    // 1. INF1 Block (size = 32 bytes)
    PushTagBE(buf, "INF1");
    PushU32BE(buf, 32);
    // Payload (24 bytes)
    for (int i = 0; i < 24; ++i) {
        PushU8(buf, static_cast<uint8_t>(i + 1));
    }

    // 2. VTX1 Block (size = 64 bytes)
    PushTagBE(buf, "VTX1");
    PushU32BE(buf, 64);
    // Payload (56 bytes)
    for (int i = 0; i < 56; ++i) {
        PushU8(buf, static_cast<uint8_t>(i + 2));
    }

    // 3. TEX1 Block (size = 32 bytes)
    PushTagBE(buf, "TEX1");
    PushU32BE(buf, 32);
    // Payload (24 bytes)
    for (int i = 0; i < 24; ++i) {
        PushU8(buf, static_cast<uint8_t>(i + 3));
    }

    // Fix file size in header (32 + 32 + 64 + 32 = 160)
    uint32_t totalSize = static_cast<uint32_t>(buf.size());
    buf[8] = static_cast<uint8_t>((totalSize >> 24) & 0xFF);
    buf[9] = static_cast<uint8_t>((totalSize >> 16) & 0xFF);
    buf[10] = static_cast<uint8_t>((totalSize >> 8) & 0xFF);
    buf[11] = static_cast<uint8_t>(totalSize & 0xFF);

    return buf;
}

std::vector<uint8_t> CreateSyntheticBdl()
{
    std::vector<uint8_t> buf;

    // Header (32 bytes)
    PushTagBE(buf, "J3D2");
    PushTagBE(buf, "bdl4");
    PushU32BE(buf, 0); // File size placeholder
    PushU32BE(buf, 2); // 2 blocks: INF1, MDL3
    for (int i = 0; i < 16; ++i) {
        PushU8(buf, 0x00);
    }

    // 1. INF1 Block (size = 32 bytes)
    PushTagBE(buf, "INF1");
    PushU32BE(buf, 32);
    for (int i = 0; i < 24; ++i) {
        PushU8(buf, 0xAA);
    }

    // 2. MDL3 Block (size = 32 bytes)
    PushTagBE(buf, "MDL3");
    PushU32BE(buf, 32);
    for (int i = 0; i < 24; ++i) {
        PushU8(buf, 0xBB);
    }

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
        std::cout << "Starting test_bmd...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterBmd(registry);
        std::any ctx;

        // 1. Test BMD Parsing
        auto syntheticBmd = CreateSyntheticBmd();
        auto bmdInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBmd);
        esfa::binary::Reader bmdReader(bmdInStream);
        bmdReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta bmdMeta{"bmd", 0, static_cast<uint32_t>(syntheticBmd.size()), "model.bmd"};
        auto parsedBmd = registry.Parse("bmd", bmdReader, bmdMeta, ctx);
        assert(parsedBmd != nullptr);

        auto bmd = std::static_pointer_cast<gcesfa::formats::BmdFile>(parsedBmd);
        assert(bmd->header.magic1 == 0x4A334432); // 'J3D2'
        assert(bmd->header.magic2 == 0x626D6433); // 'bmd3'
        assert(bmd->blocks.size() == 3);
        assert(bmd->blocks[0].tag == 0x494E4631); // 'INF1'
        assert(bmd->blocks[0].data.size() == 24);
        assert(bmd->blocks[1].tag == 0x56545831); // 'VTX1'
        assert(bmd->blocks[1].data.size() == 56);
        assert(bmd->blocks[2].tag == 0x54455831); // 'TEX1'
        assert(bmd->blocks[2].data.size() == 24);

        // 2. Test BMD Export
        auto bmdOutStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer bmdWriter(bmdOutStream);
        bmdWriter.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("bmd", bmdWriter, bmd, ctx);
        bmdWriter.Close();

        const auto& exportedBmdBytes = bmdOutStream->GetBuffer();
        assert(!exportedBmdBytes.empty());
        assert(exportedBmdBytes.size() % 32 == 0);

        // 3. Test BDL Parsing
        auto syntheticBdl = CreateSyntheticBdl();
        auto bdlInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBdl);
        esfa::binary::Reader bdlReader(bdlInStream);
        bdlReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta bdlMeta{"bdl", 0, static_cast<uint32_t>(syntheticBdl.size()), "model.bdl"};
        auto parsedBdl = registry.Parse("bdl", bdlReader, bdlMeta, ctx);
        assert(parsedBdl != nullptr);

        auto bdl = std::static_pointer_cast<gcesfa::formats::BmdFile>(parsedBdl);
        assert(bdl->header.magic1 == 0x4A334432); // 'J3D2'
        assert(bdl->header.magic2 == 0x62646C34); // 'bdl4'
        assert(bdl->blocks.size() == 2);
        assert(bdl->blocks[1].tag == 0x4D444C33); // 'MDL3'

        // 4. Test BDL Export
        auto bdlOutStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer bdlWriter(bdlOutStream);
        bdlWriter.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("bdl", bdlWriter, bdl, ctx);
        bdlWriter.Close();

        const auto& exportedBdlBytes = bdlOutStream->GetBuffer();
        assert(!exportedBdlBytes.empty());
        assert(exportedBdlBytes.size() % 32 == 0);

        std::cout << "test_bmd: Synthetic BMD and BDL tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_bmd failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
