/**
 * @file test_bmg.cpp
 *
 * Test suite for Nintendo BMG (.bmg) message text reader and writer in GCESFA.
 */

#include <cassert>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <utility>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/bounded_stream.hpp"
#include "esfa/processing/stream/file_stream.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "gcesfa/formats/j2d/bmg.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;


struct TestBmg {
    std::vector<uint8_t> bytes;
    uint32_t flwNodeOffset = 0;
};

TestBmg BuildTestBmgBytes()
{
    std::vector<uint8_t> buf;

    // 0. BMG Header (32 bytes = 0x20)
    PushU64BE(buf, 0x4D455347626D6731ULL); // 'MESGbmg1'
    PushU32BE(buf, 0);                     // fileSize placeholder
    PushU32BE(buf, 5);                     // sectionNum: INF1, DAT1, MID1, FLW1, FLI1
    PushU8(buf, 1);                        // encoding: 1 (CP1252)
    for (int i = 0; i < 15; ++i) PushU8(buf, 0);

    // 1. INF1 Section (with 20-byte entries)
    uint32_t infStart = static_cast<uint32_t>(buf.size());
    PushU32BE(buf, 0x494E4631);            // 'INF1'
    PushU32BE(buf, 0);                     // size placeholder
    PushU16BE(buf, 2);                     // entryNum = 2
    PushU16BE(buf, 20);                    // entrySize = 20 (Twilight Princess layout)
    PushU32BE(buf, 0);                     // padding

    // Entry 0
    PushU32BE(buf, 1);                     // stringOffset = 1
    PushU16BE(buf, 101);                   // messageId = 101
    PushU16BE(buf, 201);                   // eventLabelId = 201
    PushU8(buf, 1);                        // seSpeaker
    PushU8(buf, 2);                        // fukiKind
    PushU8(buf, 3);                        // outputType
    PushU8(buf, 4);                        // fukiPosType
    PushU8(buf, 5);                        // subMsgIndex
    PushU8(buf, 0);                        // arrange (0 = left)
    PushU8(buf, 7);                        // seMood
    PushU8(buf, 8);                        // cameraId
    PushU8(buf, 9);                        // baseAnmId
    PushU8(buf, 10);                       // faceAnmId
    PushU16BE(buf, 0x0400);                // boxLineCount (4 lines)

    // Entry 1
    PushU32BE(buf, 18);                    // stringOffset = 18
    PushU16BE(buf, 102);                   // messageId = 102
    PushU16BE(buf, 202);                   // eventLabelId = 202
    PushU8(buf, 11); PushU8(buf, 12); PushU8(buf, 13); PushU8(buf, 14);
    PushU8(buf, 15); PushU8(buf, 1);       // arrange (1 = center)
    PushU8(buf, 17); PushU8(buf, 18);
    PushU8(buf, 19); PushU8(buf, 20);
    PushU16BE(buf, 0x0900);                // boxLineCount (9 lines)

    while ((buf.size() - infStart) % 32 != 0) PushU8(buf, 0);
    uint32_t infSize = static_cast<uint32_t>(buf.size() - infStart);
    buf[infStart + 4] = static_cast<uint8_t>((infSize >> 24) & 0xFF);
    buf[infStart + 5] = static_cast<uint8_t>((infSize >> 16) & 0xFF);
    buf[infStart + 6] = static_cast<uint8_t>((infSize >> 8) & 0xFF);
    buf[infStart + 7] = static_cast<uint8_t>(infSize & 0xFF);

    // 2. DAT1 Section (string pool)
    uint32_t datStart = static_cast<uint32_t>(buf.size());
    PushU32BE(buf, 0x44415431);            // 'DAT1'
    PushU32BE(buf, 0);                     // size placeholder
    PushU8(buf, 0);                        // null byte at offset 0
    std::string msg1 = "Welcome to Hyrule!";
    for (char c : msg1) PushU8(buf, static_cast<uint8_t>(c));
    PushU8(buf, 0);
    std::string msg2 = "Courage Reborn!";
    for (char c : msg2) PushU8(buf, static_cast<uint8_t>(c));
    PushU8(buf, 0);

    while ((buf.size() - datStart) % 32 != 0) PushU8(buf, 0);
    uint32_t datSize = static_cast<uint32_t>(buf.size() - datStart);
    buf[datStart + 4] = static_cast<uint8_t>((datSize >> 24) & 0xFF);
    buf[datStart + 5] = static_cast<uint8_t>((datSize >> 16) & 0xFF);
    buf[datStart + 6] = static_cast<uint8_t>((datSize >> 8) & 0xFF);
    buf[datStart + 7] = static_cast<uint8_t>(datSize & 0xFF);

    // 3. MID1 Section (Message IDs)
    uint32_t midStart = static_cast<uint32_t>(buf.size());
    PushU32BE(buf, 0x4D494431);            // 'MID1'
    PushU32BE(buf, 0);                     // size placeholder
    PushU16BE(buf, 2);                     // entryNum = 2
    PushU8(buf, 0);                        // format
    PushU8(buf, 0);                        // padding
    PushU32BE(buf, 0);                     // reserved
    PushU32BE(buf, 1001);                  // messageID 0
    PushU32BE(buf, 1002);                  // messageID 1

    while ((buf.size() - midStart) % 32 != 0) PushU8(buf, 0);
    uint32_t midSize = static_cast<uint32_t>(buf.size() - midStart);
    buf[midStart + 4] = static_cast<uint8_t>((midSize >> 24) & 0xFF);
    buf[midStart + 5] = static_cast<uint8_t>((midSize >> 16) & 0xFF);
    buf[midStart + 6] = static_cast<uint8_t>((midSize >> 8) & 0xFF);
    buf[midStart + 7] = static_cast<uint8_t>(midSize & 0xFF);

    // 4. FLW1 Section (Flow nodes & branches)
    uint32_t flwStart = static_cast<uint32_t>(buf.size());
    PushU32BE(buf, 0x464C5731);            // 'FLW1'
    PushU32BE(buf, 0);                     // size placeholder
    PushU16BE(buf, 3);                     // nodeNum = 3
    PushU16BE(buf, 2);                     // branchNum = 2
    PushU32BE(buf, 0);                     // padding

    // Node 0
    PushU8(buf, 1);                        // type = 1 (Message)
    PushU8(buf, 0);                        // field01
    PushU16BE(buf, 0);                     // msgIndex
    PushU16BE(buf, 1);                     // nextNodeIndex
    PushU16BE(buf, 0);                     // param

    // Node 1
    PushU8(buf, 2);                        // type = 2 (Branch)
    PushU8(buf, 0);                        // field01
    PushU16BE(buf, 5);                     // queryIndex
    PushU16BE(buf, 0);                     // param
    PushU16BE(buf, 0xFFFF);                // nextNodeIndex

    // Node 2
    PushU8(buf, 3);                        // type = 3 (Event)
    PushU8(buf, 1);                        // field01 (event group)
    PushU16BE(buf, 0);                     // msgIndex
    PushU16BE(buf, 0xABCD);                // nextNodeIndex (high half of the union)
    PushU16BE(buf, 0x1234);                // param (low half of the union)

    // Branches
    PushU16BE(buf, 10);
    PushU16BE(buf, 20);

    while ((buf.size() - flwStart) % 32 != 0) PushU8(buf, 0);
    uint32_t flwSize = static_cast<uint32_t>(buf.size() - flwStart);
    buf[flwStart + 4] = static_cast<uint8_t>((flwSize >> 24) & 0xFF);
    buf[flwStart + 5] = static_cast<uint8_t>((flwSize >> 16) & 0xFF);
    buf[flwStart + 6] = static_cast<uint8_t>((flwSize >> 8) & 0xFF);
    buf[flwStart + 7] = static_cast<uint8_t>(flwSize & 0xFF);

    // 5. FLI1 Section (Flow Index table)
    uint32_t fliStart = static_cast<uint32_t>(buf.size());
    PushU32BE(buf, 0x464C4931);            // 'FLI1'
    PushU32BE(buf, 0);                     // size placeholder
    PushU16BE(buf, 2);                     // entryNum = 2
    PushU16BE(buf, 2);                     // entrySize = 2
    PushU32BE(buf, 0);                     // padding
    PushU16BE(buf, 0);                     // flow index 0
    PushU16BE(buf, 1);                     // flow index 1

    while ((buf.size() - fliStart) % 32 != 0) PushU8(buf, 0);
    uint32_t fliSize = static_cast<uint32_t>(buf.size() - fliStart);
    buf[fliStart + 4] = static_cast<uint8_t>((fliSize >> 24) & 0xFF);
    buf[fliStart + 5] = static_cast<uint8_t>((fliSize >> 16) & 0xFF);
    buf[fliStart + 6] = static_cast<uint8_t>((fliSize >> 8) & 0xFF);
    buf[fliStart + 7] = static_cast<uint8_t>(fliSize & 0xFF);

    // Align file size to 32 bytes
    while (buf.size() % 32 != 0) {
        PushU8(buf, 0);
    }

    // Patch BMG fileSize
    uint32_t totalLen = static_cast<uint32_t>(buf.size());
    buf[8] = static_cast<uint8_t>((totalLen >> 24) & 0xFF);
    buf[9] = static_cast<uint8_t>((totalLen >> 16) & 0xFF);
    buf[10] = static_cast<uint8_t>((totalLen >> 8) & 0xFF);
    buf[11] = static_cast<uint8_t>(totalLen & 0xFF);

    TestBmg result;
    result.bytes = std::move(buf);
    result.flwNodeOffset = flwStart + 16; // skip the 0x10 byte FLW1 block header
    return result;
}

} // anonymous namespace

int main()
{
    std::cout << "Starting test_bmg...\n";

    esfa::interface::Registry registry;
    gcesfa::formats::RegisterBmg(registry);

    std::filesystem::path tempDir = "./scratch_test_bmg";
    std::filesystem::create_directories(tempDir);
    std::filesystem::path testFile = tempDir / "test_messages.bmg";
    std::filesystem::path roundtripFile = tempDir / "test_messages_le.bmg";

    try {
        // 1. Build synthetic test BMG
        TestBmg testBmg = BuildTestBmgBytes();
        auto& bmgBytes = testBmg.bytes;
        {
            std::ofstream out(testFile, std::ios::binary);
            out.write(reinterpret_cast<const char*>(bmgBytes.data()), static_cast<std::streamsize>(bmgBytes.size()));
        }

        // 2. Parse Big-Endian BMG
        auto fileStream = std::make_shared<esfa::stream::FileStream>(testFile, esfa::stream::FileMode::Read);
        esfa::interface::AssetMeta meta{"bmg", 0, static_cast<uint32_t>(bmgBytes.size()), testFile};
        auto boundedStream = std::make_shared<esfa::stream::BoundedStream>(fileStream, meta.offset, meta.size);
        esfa::binary::Reader reader(boundedStream);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        std::any ctx;
        auto parsed = registry.Parse("bmg", reader, meta, ctx);
        auto bmg = std::static_pointer_cast<gcesfa::formats::BmgFile>(parsed);

        // Verify BMG Header
        assert(bmg->header.magic == 0x4D455347626D6731ULL);
        assert(bmg->header.sectionNum == 5);
        assert(bmg->header.encoding == 1);
        assert(bmg->blocks.size() == 5);

        // Verify INF1 Block
        assert(bmg->blocks[0].kind == gcesfa::formats::BmgBlockKind::Inf1);
        assert(bmg->blocks[0].inf1.entryNum == 2);
        assert(bmg->blocks[0].inf1.entrySize == 20);
        assert(bmg->blocks[0].inf1.entries[0].stringOffset == 1);
        assert(bmg->blocks[0].inf1.entries[0].messageId == 101);
        assert(bmg->blocks[0].inf1.entries[0].eventLabelId == 201);
        assert(bmg->blocks[0].inf1.entries[0].seSpeaker == 1);
        assert(bmg->blocks[0].inf1.entries[0].subMsgIndex == 5);
        assert(bmg->blocks[0].inf1.entries[0].arrange == 0);
        assert(bmg->blocks[0].inf1.entries[0].boxLineCount == 0x0400);

        assert(bmg->blocks[0].inf1.entries[1].stringOffset == 18);
        assert(bmg->blocks[0].inf1.entries[1].messageId == 102);
        assert(bmg->blocks[0].inf1.entries[1].eventLabelId == 202);
        assert(bmg->blocks[0].inf1.entries[1].arrange == 1);
        assert(bmg->blocks[0].inf1.entries[1].boxLineCount == 0x0900);

        // Verify DAT1 Block
        assert(bmg->blocks[1].kind == gcesfa::formats::BmgBlockKind::Dat1);
        assert(!bmg->blocks[1].dat1.data.empty());
        const char* str1 = reinterpret_cast<const char*>(bmg->blocks[1].dat1.data.data() + 1);
        assert(std::strcmp(str1, "Welcome to Hyrule!") == 0);

        // Verify MID1 Block
        assert(bmg->blocks[2].kind == gcesfa::formats::BmgBlockKind::Mid1);
        assert(bmg->blocks[2].mid1.entryNum == 2);
        assert(bmg->blocks[2].mid1.messageIDs.size() == 2);
        assert(bmg->blocks[2].mid1.messageIDs[0] == 1001);
        assert(bmg->blocks[2].mid1.messageIDs[1] == 1002);

        // Verify FLW1 Block
        assert(bmg->blocks[3].kind == gcesfa::formats::BmgBlockKind::Flw1);
        assert(bmg->blocks[3].flw1.nodeNum == 3);
        assert(bmg->blocks[3].flw1.branchNum == 2);
        assert(bmg->blocks[3].flw1.nodes[0].type == 1);
        assert(bmg->blocks[3].flw1.nodes[0].nextNodeIndex == 1);
        assert(bmg->blocks[3].flw1.nodes[1].type == 2);
        assert(bmg->blocks[3].flw1.nodes[1].msgIndex == 5);

        using gcesfa::formats::BmgFlowNodeType;
        assert(bmg->blocks[3].flw1.nodes[2].type == static_cast<uint8_t>(BmgFlowNodeType::Event));
        assert(bmg->blocks[3].flw1.nodes[2].nextNodeIndex == 0xABCD);
        assert(bmg->blocks[3].flw1.nodes[2].param == 0x1234);
        assert(((static_cast<uint32_t>(bmg->blocks[3].flw1.nodes[2].nextNodeIndex) << 16) | bmg->blocks[3].flw1.nodes[2].param) == 0xABCD1234u);

        assert(bmg->blocks[3].flw1.branches[0] == 10);
        assert(bmg->blocks[3].flw1.branches[1] == 20);

        // Verify FLI1 Block
        assert(bmg->blocks[4].kind == gcesfa::formats::BmgBlockKind::Fli1);
        assert(bmg->blocks[4].fli1.entryNum == 2);

        // Export to Native Little-Endian
        auto outFileStream = std::make_shared<esfa::stream::FileStream>(roundtripFile, esfa::stream::FileMode::Write);
        auto outBounded = std::make_shared<esfa::stream::BoundedStream>(outFileStream, 0, 1024 * 1024);
        esfa::binary::Writer writer(outBounded);
        writer.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("bmg", writer, bmg, ctx);
        writer.Close();

        auto leFile = ReadFile(roundtripFile);
        assert(std::memcmp(leFile.data(), "GSEM1gmb", 8) == 0);
        assert(leFile.size() % 32 == 0);
        assert(leFile.size() == bmgBytes.size());

        const uint8_t* nodesStart = leFile.data() + testBmg.flwNodeOffset;

        assert(nodesStart[4] == 0x01 && nodesStart[5] == 0x00 && nodesStart[6] == 0x00 && nodesStart[7] == 0x00);

        const uint8_t* eventNode = nodesStart + 2 * 8;
        assert(eventNode[4] == 0x34 && eventNode[5] == 0x12 && eventNode[6] == 0xCD && eventNode[7] == 0xAB);

        std::filesystem::remove(testFile);
        std::filesystem::remove(roundtripFile);
        std::filesystem::remove(tempDir);

        std::cout << "test_bmg: Synthetic BMG tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_bmg failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
