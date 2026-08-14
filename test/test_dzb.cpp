/**
 * @file test_dzb.cpp
 *
 * Test suite for Nintendo DZB 3D octree collision mesh reader and writer in GCESFA.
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
#include "gcesfa/formats/dzb.hpp"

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

std::vector<uint8_t> CreateSyntheticDzb()
{
    std::vector<uint8_t> buf;

    uint32_t vtxCount = 4;
    uint32_t triCount = 2;
    uint32_t blkCount = 1;
    uint32_t treeCount = 1;
    uint32_t grpCount = 1;
    uint32_t propCount = 1;

    uint32_t currentPos = 52; // Header size
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t vtxOffset = currentPos;
    currentPos += vtxCount * 12;
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t triOffset = currentPos;
    currentPos += triCount * 10;
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t blkOffset = currentPos;
    currentPos += blkCount * 2;
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t treeOffset = currentPos;
    currentPos += treeCount * 20;
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t grpOffset = currentPos;
    currentPos += grpCount * 52;
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t propOffset = currentPos;
    currentPos += propCount * 16;
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    // 1. Write Header (52 bytes)
    PushU32BE(buf, vtxCount);
    PushU32BE(buf, vtxOffset);
    PushU32BE(buf, triCount);
    PushU32BE(buf, triOffset);
    PushU32BE(buf, blkCount);
    PushU32BE(buf, blkOffset);
    PushU32BE(buf, treeCount);
    PushU32BE(buf, treeOffset);
    PushU32BE(buf, grpCount);
    PushU32BE(buf, grpOffset);
    PushU32BE(buf, propCount);
    PushU32BE(buf, propOffset);
    PushU32BE(buf, 0); // padding

    while (buf.size() < vtxOffset) PushU8(buf, 0);

    // 2. Write 4 Vertices (quad at y=0)
    // V0: (-100, 0, -100)
    PushFloatBE(buf, -100.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, -100.0f);
    // V1: (100, 0, -100)
    PushFloatBE(buf, 100.0f);  PushFloatBE(buf, 0.0f); PushFloatBE(buf, -100.0f);
    // V2: (100, 0, 100)
    PushFloatBE(buf, 100.0f);  PushFloatBE(buf, 0.0f); PushFloatBE(buf, 100.0f);
    // V3: (-100, 0, 100)
    PushFloatBE(buf, -100.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 100.0f);

    while (buf.size() < triOffset) PushU8(buf, 0);

    // 3. Write 2 Triangles
    // T0: (0, 1, 2, prop=0, grp=0)
    PushU16BE(buf, 0); PushU16BE(buf, 1); PushU16BE(buf, 2); PushU16BE(buf, 0); PushU16BE(buf, 0);
    // T1: (0, 2, 3, prop=0, grp=0)
    PushU16BE(buf, 0); PushU16BE(buf, 2); PushU16BE(buf, 3); PushU16BE(buf, 0); PushU16BE(buf, 0);

    while (buf.size() < blkOffset) PushU8(buf, 0);

    // 4. Write 1 Block
    PushU16BE(buf, 0); // startTriIndex = 0

    while (buf.size() < treeOffset) PushU8(buf, 0);

    // 5. Write 1 Tree Node
    PushU16BE(buf, 1); // flag = 1 (leaf)
    PushU16BE(buf, 0xFFFF); // parentId = none
    PushU16BE(buf, 0); // id[0] = block 0
    for (int k = 1; k < 8; ++k) PushU16BE(buf, 0xFFFF);

    while (buf.size() < grpOffset) PushU8(buf, 0);

    // 6. Write 1 Group (52 bytes)
    PushU32BE(buf, 0); // nameOffset
    PushFloatBE(buf, 1.0f); PushFloatBE(buf, 1.0f); PushFloatBE(buf, 1.0f); // scale
    PushU16BE(buf, 0); PushU16BE(buf, 0); PushU16BE(buf, 0); // rotation
    PushU16BE(buf, 0); // pad
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f); // translation
    PushU16BE(buf, 0xFFFF); // parent
    PushU16BE(buf, 0xFFFF); // nextSibling
    PushU16BE(buf, 0xFFFF); // firstChild
    PushU16BE(buf, 0);      // roomId
    PushU16BE(buf, 0);      // firstVtxIdx
    PushU16BE(buf, 0);      // treeIdx
    PushU32BE(buf, 0);      // info

    while (buf.size() < propOffset) PushU8(buf, 0);

    // 7. Write 1 Property (16 bytes)
    PushU32BE(buf, 0x00000001); // info0
    PushU32BE(buf, 0x00000002); // info1
    PushU32BE(buf, 0x00000000); // info2
    PushU32BE(buf, 0x00000000); // passFlag

    while (buf.size() < currentPos) PushU8(buf, 0);

    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_dzb...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterDzb(registry);

        // 1. Test DZB Parsing
        auto syntheticData = CreateSyntheticDzb();
        auto inStream = std::make_shared<esfa::stream::MemoryStream>(syntheticData);
        esfa::binary::Reader reader(inStream);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta meta{"dzb", 0, static_cast<uint32_t>(syntheticData.size()), "test.dzb"};
        std::any ctx;

        auto parsed = registry.Parse("dzb", reader, meta, ctx);
        assert(parsed != nullptr);

        auto dzb = std::static_pointer_cast<gcesfa::formats::DzbFile>(parsed);
        assert(dzb->header.vtxCount == 4);
        assert(dzb->vertices.size() == 4);
        assert(dzb->vertices[0].x == -100.0f);
        assert(dzb->vertices[2].z == 100.0f);

        assert(dzb->header.triCount == 2);
        assert(dzb->triangles.size() == 2);
        assert(dzb->triangles[0].vtx0 == 0);
        assert(dzb->triangles[0].vtx1 == 1);
        assert(dzb->triangles[0].vtx2 == 2);

        assert(dzb->header.blkCount == 1);
        assert(dzb->blocks.size() == 1);
        assert(dzb->blocks[0].startTriIndex == 0);

        assert(dzb->header.treeCount == 1);
        assert(dzb->treeNodes.size() == 1);
        assert(dzb->treeNodes[0].flag == 1);

        assert(dzb->header.grpCount == 1);
        assert(dzb->groups.size() == 1);

        assert(dzb->header.propCount == 1);
        assert(dzb->properties.size() == 1);
        assert(dzb->properties[0].info0 == 0x00000001);

        // 2. Test DZB Export
        auto outStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer writer(outStream);
        writer.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("dzb", writer, dzb, ctx);
        writer.Close();

        const auto& exportedBytes = outStream->GetBuffer();
        assert(!exportedBytes.empty());
        assert(exportedBytes.size() % 4 == 0);

        std::cout << "test_dzb: Synthetic DZB tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_dzb failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
