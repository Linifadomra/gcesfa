/**
 * @file test_kcl.cpp
 *
 * Test suite for Nintendo KCL 3D spatial collision mesh reader and writer in GCESFA.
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
#include "gcesfa/formats/kcl.hpp"

namespace {

void PushU8(std::vector<uint8_t>& buf, uint8_t val)
{
    buf.push_back(val);
}

void PushU16BE(std::vector<uint8_t>& buf, uint16_t val)
{
    buf.push_back(static_cast<uint8_t>((val >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>(val & 0xFF));
}

void PushU32BE(std::vector<uint8_t>& buf, uint32_t val)
{
    buf.push_back(static_cast<uint8_t>((val >> 24) & 0xFF));
    buf.push_back(static_cast<uint8_t>((val >> 16) & 0xFF));
    buf.push_back(static_cast<uint8_t>((val >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>(val & 0xFF));
}

void PushFloatBE(std::vector<uint8_t>& buf, float val)
{
    uint32_t raw = 0;
    std::memcpy(&raw, &val, sizeof(float));
    PushU32BE(buf, raw);
}

std::vector<uint8_t> CreateSyntheticKcl()
{
    std::vector<uint8_t> buf;

    uint32_t posCount = 3;
    uint32_t nrmCount = 1;
    uint32_t prismCount = 1;
    uint32_t blockSize = 16;

    uint32_t posOffset = 64; // Header size
    uint32_t nrmOffset = posOffset + posCount * 12;
    uint32_t prismOffset = nrmOffset + nrmCount * 12;
    uint32_t blockOffset = prismOffset + prismCount * 16;

    // 1. Write Header (64 bytes)
    PushU32BE(buf, posOffset);
    PushU32BE(buf, nrmOffset);
    PushU32BE(buf, prismOffset);
    PushU32BE(buf, blockOffset);
    PushFloatBE(buf, 20.0f);     // prismThickness
    PushFloatBE(buf, -100.0f);   // minPos.x
    PushFloatBE(buf, 0.0f);      // minPos.y
    PushFloatBE(buf, -100.0f);   // minPos.z
    PushU32BE(buf, 0x00000007);  // maskX
    PushU32BE(buf, 0x00000007);  // maskY
    PushU32BE(buf, 0x00000007);  // maskZ
    PushU32BE(buf, 5);           // shiftWidth
    PushU32BE(buf, 3);           // shiftX
    PushU32BE(buf, 6);           // shiftXY
    PushU32BE(buf, 0);           // padding[0]
    PushU32BE(buf, 0);           // padding[1]

    // 2. Write Positions (3 * 12 bytes = 36 bytes)
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f);
    PushFloatBE(buf, 100.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f);
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 100.0f);

    // 3. Write Normals (1 * 12 bytes = 12 bytes)
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 1.0f); PushFloatBE(buf, 0.0f);

    // 4. Write Prism (1 * 16 bytes = 16 bytes)
    PushFloatBE(buf, 50.0f);     // length
    PushU16BE(buf, 0);           // posIndex
    PushU16BE(buf, 0);           // dirIndex
    PushU16BE(buf, 0);           // normalAIndex
    PushU16BE(buf, 0);           // normalBIndex
    PushU16BE(buf, 0);           // normalCIndex
    PushU16BE(buf, 0x0001);      // attribute

    // 5. Write Spatial Blocks (16 bytes)
    for (uint32_t i = 0; i < blockSize; ++i) {
        PushU8(buf, static_cast<uint8_t>(i));
    }

    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_kcl...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterKcl(registry);

        // 1. Test KCL Parsing
        auto syntheticData = CreateSyntheticKcl();
        auto inStream = std::make_shared<esfa::stream::MemoryStream>(syntheticData);
        esfa::binary::Reader reader(inStream);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta meta{"kcl", 0, static_cast<uint32_t>(syntheticData.size()), "test.kcl"};
        std::any ctx;

        auto parsed = registry.Parse("kcl", reader, meta, ctx);
        assert(parsed != nullptr);

        auto kcl = std::static_pointer_cast<gcesfa::formats::KclFile>(parsed);
        assert(kcl->positions.size() == 3);
        assert(kcl->normals.size() == 1);
        assert(kcl->prisms.size() == 1);
        assert(kcl->prisms[0].attribute == 0x0001);
        assert(kcl->spatialBlocks.size() == 16);

        // 2. Test KCL Export
        auto outStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer writer(outStream);
        writer.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("kcl", writer, kcl, ctx);
        writer.Close();

        const auto& exportedBytes = outStream->GetBuffer();
        assert(!exportedBytes.empty());
        assert(exportedBytes.size() % 4 == 0);

        std::cout << "test_kcl: Synthetic KCL tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_kcl failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
