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
#include "gcesfa/formats/j3d/bmd.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;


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
    // Payload (24 bytes): flags(2), pad(2), packetCount(4), vtxCount(4), hierarchyOff=0(4), pad(8)
    for (int i = 0; i < 24; ++i) {
        PushU8(buf, 0x00);
    }

    // 2. VTX1 Block (size = 0x72 bytes)
    PushTagBE(buf, "VTX1");
    PushU32BE(buf, 0x72);
    // Payload: 14 u32 array offsets ([0] = format table, [1] = positions),
    PushU32BE(buf, 0x52); // format table offset
    PushU32BE(buf, 0x40); // position array offset
    for (int i = 0; i < 12; ++i) {
        PushU32BE(buf, 0);
    }

    const uint16_t positions[9] = {0x1234, 0x5678, 0x9ABC, 0x1111, 0x2222,
                                   0x3333, 0x4444, 0x5555, 0x6666};
    for (uint16_t value : positions) {
        PushU16BE(buf, value);
    }

    PushU32BE(buf, 9);    // GX_VA_POS
    PushU32BE(buf, 1);    // GX_POS_XYZ
    PushU32BE(buf, 3);    // GX_S16
    PushU32BE(buf, 0);    // fraction + padding
    PushU32BE(buf, 0xFF); // GX_VA_NULL
    PushU32BE(buf, 0);
    PushU32BE(buf, 0);
    PushU32BE(buf, 0);

    // 3. TEX1 Block (size = 32 bytes)
    PushTagBE(buf, "TEX1");
    PushU32BE(buf, 32);
    // Payload (24 bytes): textureCount(2), pad(2), texHeaderOff=0(4), nameTableOff=0(4), pad(12)
    for (int i = 0; i < 24; ++i) {
        PushU8(buf, 0x00);
    }

    // Fix file size in header (32 + 32 + 0x72 + 32)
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
        PushU8(buf, 0x00);
    }

    // 2. MDL3 Block (size = 64 bytes)
    PushTagBE(buf, "MDL3");
    PushU32BE(buf, 64);
    // Payload (56 bytes): materialCount(2), pad(2), 6x u32 array offsets (all 0 = empty), pad(28)
    for (int i = 0; i < 56; ++i) {
        PushU8(buf, 0x00);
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
        assert(bmd->blocks[1].data.size() == 0x6A);
        assert(bmd->blocks[2].tag == 0x54455831); // 'TEX1'
        assert(bmd->blocks[2].data.size() == 24);
        const auto& vtx = bmd->blocks[1].data;
        assert(vtx[0x00] == 0x52);
        assert(vtx[0x04] == 0x40);
        assert(vtx[0x38] == 0x34 && vtx[0x39] == 0x12);
        assert(vtx[0x3A] == 0x78 && vtx[0x3B] == 0x56);
        assert(vtx[0x48] == 0x66 && vtx[0x49] == 0x66);
        assert(vtx[0x4A] == 0x09);                      // GX_VA_POS
        assert(vtx[0x52] == 0x03);                      // GX_S16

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
