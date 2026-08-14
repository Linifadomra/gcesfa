/**
 * @file test_brk.cpp
 *
 * Test suite for Nintendo J3D BRK TEV color register animation reader and writer in GCESFA.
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
#include "gcesfa/formats/brk.hpp"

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

std::vector<uint8_t> CreateSyntheticBrk()
{
    std::vector<uint8_t> buf;

    // Header (32 bytes)
    PushTagBE(buf, "J3D1");
    PushTagBE(buf, "brk1");
    PushU32BE(buf, 0); // File size placeholder
    PushU32BE(buf, 1); // 1 block: TRK1
    for (int i = 0; i < 16; ++i) {
        PushU8(buf, 0x00);
    }

    // 1. TRK1 Block (size = 64 bytes)
    PushTagBE(buf, "TRK1");
    PushU32BE(buf, 64);
    // Payload (56 bytes)
    for (int i = 0; i < 56; ++i) {
        PushU8(buf, static_cast<uint8_t>(i + 3));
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
        std::cout << "Starting test_brk...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterBrk(registry);
        std::any ctx;

        // 1. Test BRK Parsing
        auto syntheticBrk = CreateSyntheticBrk();
        auto brkInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBrk);
        esfa::binary::Reader brkReader(brkInStream);
        brkReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta brkMeta{"brk", 0, static_cast<uint32_t>(syntheticBrk.size()), "anim.brk"};
        auto parsedBrk = registry.Parse("brk", brkReader, brkMeta, ctx);
        assert(parsedBrk != nullptr);

        auto brk = std::static_pointer_cast<gcesfa::formats::BrkFile>(parsedBrk);
        assert(brk->header.magic1 == 0x4A334431); // 'J3D1'
        assert(brk->header.magic2 == 0x62726B31); // 'brk1'
        assert(brk->blocks.size() == 1);
        assert(brk->blocks[0].tag == 0x54524B31); // 'TRK1'
        assert(brk->blocks[0].data.size() == 56);

        // 2. Test BRK Export
        auto brkOutStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer brkWriter(brkOutStream);
        brkWriter.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("brk", brkWriter, brk, ctx);
        brkWriter.Close();

        const auto& exportedBrkBytes = brkOutStream->GetBuffer();
        assert(!exportedBrkBytes.empty());
        assert(exportedBrkBytes.size() % 32 == 0);

        // 3. Test BRK1 format registration
        auto brk1InStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBrk);
        esfa::binary::Reader brk1Reader(brk1InStream);
        brk1Reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta brk1Meta{"brk1", 0, static_cast<uint32_t>(syntheticBrk.size()), "anim.brk1"};
        auto parsedBrk1 = registry.Parse("brk1", brk1Reader, brk1Meta, ctx);
        assert(parsedBrk1 != nullptr);

        std::cout << "test_brk: Synthetic BRK tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_brk failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
