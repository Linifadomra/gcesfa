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
#include "gcesfa/formats/scene/kcl.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;


std::vector<uint8_t> CreateSyntheticKcl()
{
    std::vector<uint8_t> buf;

    uint32_t posCount = 3;
    uint32_t nrmCount = 2;
    uint32_t prismCount = 1;
    uint32_t blockSize = 16;

    uint32_t posOffset = 56; // Header size
    uint32_t nrmOffset = posOffset + posCount * 12;
    uint32_t prismOffset = nrmOffset + nrmCount * 12 - 16;
    uint32_t blockOffset = prismOffset + 16 + prismCount * 16;

    // 1. Write Header (56 bytes)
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

    // 2. Write Positions (3 * 12 bytes = 36 bytes)
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f);
    PushFloatBE(buf, 100.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f);
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 100.0f);

    // 3. Write Normals (2 * 12 bytes = 24 bytes)
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 1.0f); PushFloatBE(buf, 0.0f);
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 1.0f);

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

std::vector<uint8_t> CreateHierarchicalKcl()
{
    std::vector<uint8_t> buf;

    uint32_t posCount = 3;
    uint32_t nrmCount = 2;
    uint32_t prismCount = 2;

    uint32_t posOffset = 56;
    uint32_t nrmOffset = posOffset + posCount * 12;
    uint32_t prismOffset = nrmOffset + nrmCount * 12 - 16;
    uint32_t blockOffset = prismOffset + 16 + prismCount * 16;

    // Header (56 bytes)
    PushU32BE(buf, posOffset);
    PushU32BE(buf, nrmOffset);
    PushU32BE(buf, prismOffset);
    PushU32BE(buf, blockOffset);
    PushFloatBE(buf, 20.0f);     // prismThickness
    PushFloatBE(buf, -100.0f);   // minPos.x
    PushFloatBE(buf, 0.0f);      // minPos.y
    PushFloatBE(buf, -100.0f);   // minPos.z
    PushU32BE(buf, 0xFFFFFFE0);  // maskX (~maskX = 31, >> 5 = 0)
    PushU32BE(buf, 0xFFFFFFE0);  // maskY (~maskY = 31, >> 5 = 0)
    PushU32BE(buf, 0xFFFFFFE0);  // maskZ (~maskZ = 31, >> 5 = 0)
    PushU32BE(buf, 5);           // shiftWidth
    PushU32BE(buf, 0);           // shiftX
    PushU32BE(buf, 0);           // shiftXY

    // Positions (36 bytes)
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f);
    PushFloatBE(buf, 100.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f);
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 100.0f);

    // Normals (24 bytes)
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 1.0f); PushFloatBE(buf, 0.0f);
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 1.0f);

    // Prisms (32 bytes)
    PushFloatBE(buf, 50.0f); PushU16BE(buf, 0); PushU16BE(buf, 0);
    PushU16BE(buf, 0); PushU16BE(buf, 0); PushU16BE(buf, 0); PushU16BE(buf, 0x0001);

    PushFloatBE(buf, 60.0f); PushU16BE(buf, 1); PushU16BE(buf, 0);
    PushU16BE(buf, 0); PushU16BE(buf, 0); PushU16BE(buf, 0); PushU16BE(buf, 0x0002);

    // Spatial Blocks:
    // Offset 0: Root table (1 entry): branch offset pointing to Branch Node 1 at byte offset 4
    PushU32BE(buf, 4);

    // Offset 4..35: Branch Node 1 (8 x 4 = 32 bytes)
    // Child 0: Leaf offset at byte 36 (relative to Branch Node 1, so 36 - 4 = 32 -> MSB set: 0x80000020)
    PushU32BE(buf, 0x80000020);
    for (int c = 1; c < 8; ++c) {
        PushU32BE(buf, 0x80000020);
    }

    // Offset 36..43: Leaf List 1 (Header/Count word = 0, followed by Prism 1, Prism 2, 0)
    PushU16BE(buf, 0x0000); // Leaf list count / dummy header (at leafOffset)
    PushU16BE(buf, 0x0001); // Prism 1 (at leafOffset + 2)
    PushU16BE(buf, 0x0002); // Prism 2 (at leafOffset + 4)
    PushU16BE(buf, 0x0000); // Terminator 0 (at leafOffset + 6)

    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_kcl...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterKcl(registry);

        // 1. Test Simple KCL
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
        assert(kcl->normals.size() == 2);
        assert(kcl->prisms.size() == 1);
        assert(kcl->prisms[0].attribute == 0x0001);

        // 2. Test Hierarchical KCL with Octree and Leaves
        auto hierData = CreateHierarchicalKcl();
        auto hierInStream = std::make_shared<esfa::stream::MemoryStream>(hierData);
        esfa::binary::Reader hierReader(hierInStream);
        hierReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta hierMeta{"kcl", 0, static_cast<uint32_t>(hierData.size()), "hier.kcl"};
        auto hierParsed = registry.Parse("kcl", hierReader, hierMeta, ctx);
        assert(hierParsed != nullptr);

        auto hierKcl = std::static_pointer_cast<gcesfa::formats::KclFile>(hierParsed);
        auto outStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer writer(outStream);
        writer.SetEndianness(esfa::bit::Endianness::Little);

        registry.Export("kcl", writer, hierKcl, ctx);
        writer.Close();

        const auto& exportedBytes = outStream->GetBuffer();
        assert(!exportedBytes.empty());

        uint32_t headerBlockOff = *reinterpret_cast<const uint32_t*>(&exportedBytes[12]);
        uint32_t blockStart = headerBlockOff;
        assert(exportedBytes.size() >= blockStart + 44);

        uint32_t rootVal = *reinterpret_cast<const uint32_t*>(&exportedBytes[blockStart]);
        assert(rootVal == 4);

        // Branch Node child 0 at blockStart + 4 should be 0x80000020 in Little-Endian:
        uint32_t child0 = *reinterpret_cast<const uint32_t*>(&exportedBytes[blockStart + 4]);
        assert(child0 == 0x80000020);

        // Leaf List at blockStart + 36: header word at +36, prism 1 at +38, prism 2 at +40, 0 at +42 in Little-Endian uint16:
        uint16_t leafHeader = *reinterpret_cast<const uint16_t*>(&exportedBytes[blockStart + 36]);
        uint16_t leafPrism1 = *reinterpret_cast<const uint16_t*>(&exportedBytes[blockStart + 38]);
        uint16_t leafPrism2 = *reinterpret_cast<const uint16_t*>(&exportedBytes[blockStart + 40]);
        uint16_t leafTerm = *reinterpret_cast<const uint16_t*>(&exportedBytes[blockStart + 42]);
        assert(leafHeader == 0);
        assert(leafPrism1 == 1);
        assert(leafPrism2 == 2);
        assert(leafTerm == 0);

        std::cout << "test_kcl: Synthetic and Hierarchical KCL tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_kcl failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
