/**
 * @file test_btk.cpp
 *
 * Test suite for Nintendo J3D BTK texture SRT animation reader and writer in GCESFA.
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
#include "gcesfa/formats/btk.hpp"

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

std::vector<uint8_t> CreateSyntheticBtk()
{
    std::vector<uint8_t> buf;

    // Header (32 bytes)
    PushTagBE(buf, "J3D1");
    PushTagBE(buf, "btk1");
    PushU32BE(buf, 0); // File size placeholder
    PushU32BE(buf, 1); // 1 block: TTK1
    for (int i = 0; i < 16; ++i) {
        PushU8(buf, 0x00);
    }

    // 1. TTK1 Block (size = 64 bytes)
    PushTagBE(buf, "TTK1");
    PushU32BE(buf, 64);
    // Payload (56 bytes)
    for (int i = 0; i < 56; ++i) {
        PushU8(buf, static_cast<uint8_t>(i + 5));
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
        std::cout << "Starting test_btk...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterBtk(registry);
        std::any ctx;

        // 1. Test BTK Parsing
        auto syntheticBtk = CreateSyntheticBtk();
        auto btkInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBtk);
        esfa::binary::Reader btkReader(btkInStream);
        btkReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta btkMeta{"btk", 0, static_cast<uint32_t>(syntheticBtk.size()), "anim.btk"};
        auto parsedBtk = registry.Parse("btk", btkReader, btkMeta, ctx);
        assert(parsedBtk != nullptr);

        auto btk = std::static_pointer_cast<gcesfa::formats::BtkFile>(parsedBtk);
        assert(btk->header.magic1 == 0x4A334431); // 'J3D1'
        assert(btk->header.magic2 == 0x62746B31); // 'btk1'
        assert(btk->blocks.size() == 1);
        assert(btk->blocks[0].tag == 0x54544B31); // 'TTK1'
        assert(btk->blocks[0].data.size() == 56);

        // 2. Test BTK Export
        auto btkOutStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer btkWriter(btkOutStream);
        btkWriter.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("btk", btkWriter, btk, ctx);
        btkWriter.Close();

        const auto& exportedBtkBytes = btkOutStream->GetBuffer();
        assert(!exportedBtkBytes.empty());
        assert(exportedBtkBytes.size() % 32 == 0);

        // 3. Test BTK1 format registration
        auto btk1InStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBtk);
        esfa::binary::Reader btk1Reader(btk1InStream);
        btk1Reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta btk1Meta{"btk1", 0, static_cast<uint32_t>(syntheticBtk.size()), "anim.btk1"};
        auto parsedBtk1 = registry.Parse("btk1", btk1Reader, btk1Meta, ctx);
        assert(parsedBtk1 != nullptr);

        std::cout << "test_btk: Synthetic BTK tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_btk failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
