/**
 * @file test_blo.cpp
 *
 * Test suite for Nintendo J2D Screen Layout (.blo) reader and writer in GCESFA.
 */

#include <cassert>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/bounded_stream.hpp"
#include "esfa/processing/stream/file_stream.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "gcesfa/formats/blo.hpp"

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

void PushU64BE(std::vector<uint8_t>& buf, uint64_t val)
{
    for (int i = 7; i >= 0; --i) {
        buf.push_back(static_cast<uint8_t>((val >> (i * 8)) & 0xFF));
    }
}

void PushFloatBE(std::vector<uint8_t>& buf, float val)
{
    uint32_t raw = 0;
    std::memcpy(&raw, &val, sizeof(float));
    PushU32BE(buf, raw);
}

void WriteTestFile(const std::filesystem::path& path, const std::vector<uint8_t>& bytes)
{
    std::ofstream file(path, std::ios::binary);
    assert(file.is_open());
    file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

std::vector<uint8_t> ReadFile(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    assert(file.is_open());
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

std::vector<uint8_t> BuildTestBloBytes()
{
    std::vector<uint8_t> buf;

    // 0. SCRN Header (32 bytes)
    PushU32BE(buf, 0x5343524E); // 'SCRN'
    PushU32BE(buf, 0x626C6F32); // 'blo2'
    PushU32BE(buf, 0);          // fileSize placeholder
    PushU32BE(buf, 11);         // blockNum: INF1, TEX1, FNT1, MAT1, PAN2, BGN1, PIC2, TBX2, WIN2, END1, EXT1
    for (int i = 0; i < 16; ++i) PushU8(buf, 0);

    // 1. INF1 (32 bytes)
    PushU32BE(buf, 0x494E4631); // 'INF1'
    PushU32BE(buf, 32);
    PushU16BE(buf, 640);        // width
    PushU16BE(buf, 480);        // height
    PushU8(buf, 0xFF); PushU8(buf, 0xAA); PushU8(buf, 0x55); PushU8(buf, 0xFF); // color
    for (int i = 0; i < 16; ++i) PushU8(buf, 0);

    // 2. TEX1
    uint32_t tex1Start = static_cast<uint32_t>(buf.size());
    PushU32BE(buf, 0x54455831); // 'TEX1'
    PushU32BE(buf, 0);          // size placeholder
    PushU16BE(buf, 1);          // count = 1
    PushU16BE(buf, 0xFFFF);     // pad
    PushU32BE(buf, 0x10);       // stringBlockOffset
    PushU16BE(buf, 1);          // ResNTAB entryNum
    PushU16BE(buf, 0);          // ResNTAB pad
    PushU16BE(buf, 0x1234);     // hash
    PushU16BE(buf, 8);          // string offset
    std::string texName = "test.bti";
    for (char c : texName) PushU8(buf, static_cast<uint8_t>(c));
    PushU8(buf, 0);
    while ((buf.size() - tex1Start) % 4 != 0) PushU8(buf, 0);
    uint32_t tex1Size = static_cast<uint32_t>(buf.size() - tex1Start);
    buf[tex1Start + 4] = static_cast<uint8_t>((tex1Size >> 24) & 0xFF);
    buf[tex1Start + 5] = static_cast<uint8_t>((tex1Size >> 16) & 0xFF);
    buf[tex1Start + 6] = static_cast<uint8_t>((tex1Size >> 8) & 0xFF);
    buf[tex1Start + 7] = static_cast<uint8_t>(tex1Size & 0xFF);

    // 3. FNT1
    uint32_t fnt1Start = static_cast<uint32_t>(buf.size());
    PushU32BE(buf, 0x464E5431); // 'FNT1'
    PushU32BE(buf, 0);          // size placeholder
    PushU16BE(buf, 1);
    PushU16BE(buf, 0xFFFF);
    PushU32BE(buf, 0x10);
    PushU16BE(buf, 1);
    PushU16BE(buf, 0);
    PushU16BE(buf, 0x5678);
    PushU16BE(buf, 8);
    std::string fntName = "test.bfn";
    for (char c : fntName) PushU8(buf, static_cast<uint8_t>(c));
    PushU8(buf, 0);
    while ((buf.size() - fnt1Start) % 4 != 0) PushU8(buf, 0);
    uint32_t fnt1Size = static_cast<uint32_t>(buf.size() - fnt1Start);
    buf[fnt1Start + 4] = static_cast<uint8_t>((fnt1Size >> 24) & 0xFF);
    buf[fnt1Start + 5] = static_cast<uint8_t>((fnt1Size >> 16) & 0xFF);
    buf[fnt1Start + 6] = static_cast<uint8_t>((fnt1Size >> 8) & 0xFF);
    buf[fnt1Start + 7] = static_cast<uint8_t>(fnt1Size & 0xFF);

    // 4. MAT1 Block
    uint32_t matStart = static_cast<uint32_t>(buf.size());
    PushU32BE(buf, 0x4D415431); // 'MAT1'
    PushU32BE(buf, 0);          // size placeholder
    PushU16BE(buf, 1);          // materialNum = 1
    PushU16BE(buf, 0);

    // 23 offset fields (0x0C to 0x64 inclusive)
    uint32_t offInitData = 0x68;
    uint32_t offMatIndices = offInitData + 0xE8;
    uint32_t offTexNumbers = offMatIndices + 2;
    uint32_t offTevColors = offTexNumbers + 2;

    PushU32BE(buf, offInitData);   // 0: initData
    PushU32BE(buf, offMatIndices); // 1: matIndices
    PushU32BE(buf, 0);             // 2: resNTAB
    PushU32BE(buf, 0);             // 3: indData
    PushU32BE(buf, 0);             // 4: cullMode
    PushU32BE(buf, 0);             // 5: matColor
    PushU32BE(buf, 0);             // 6: colorChanNum
    PushU32BE(buf, 0);             // 7: colorChanInfo
    PushU32BE(buf, 0);             // 8: texGenNum
    PushU32BE(buf, 0);             // 9: texCoordInfo
    PushU32BE(buf, 0);             // 10: texMtxInfo
    PushU32BE(buf, offTexNumbers); // 11: texNumbers
    PushU32BE(buf, 0);             // 12: fontNumbers
    PushU32BE(buf, 0);             // 13: tevOrderInfo
    PushU32BE(buf, offTevColors);  // 14: tevColors
    PushU32BE(buf, 0);             // 15: tevKColors
    PushU32BE(buf, 0);             // 16: tevStageNum
    PushU32BE(buf, 0);             // 17: tevStageInfo
    PushU32BE(buf, 0);             // 18: tevSwapModeInfo
    PushU32BE(buf, 0);             // 19: tevSwapModeTableInfo
    PushU32BE(buf, 0);             // 20: alphaCompInfo
    PushU32BE(buf, 0);             // 21: blendInfo
    PushU32BE(buf, 0);             // 22: dither

    // InitData payload (0xE8 = 232 bytes)
    PushU8(buf, 1);    // materialMode
    PushU8(buf, 0);    // cullModeIndex
    PushU8(buf, 0);    // colorChanNumIndex
    PushU8(buf, 0);    // texGenNumIndex
    PushU8(buf, 1);    // tevStageNumIndex
    PushU8(buf, 0);    // ditherIndex
    PushU8(buf, 0);    // materialAlphaCalc
    PushU8(buf, 0);    // reserved07

    PushU16BE(buf, 0); PushU16BE(buf, 0xFFFF); // matColorIndices[2]
    for (int i = 0; i < 4; ++i) PushU16BE(buf, static_cast<uint16_t>(i)); // colorChanIndices[4]
    for (int i = 0; i < 8; ++i) PushU16BE(buf, 0xFFFF);                   // texCoordIndices[8]
    for (int i = 0; i < 10; ++i) PushU16BE(buf, 0xFFFF);                  // texMtxIndices[10]
    for (int i = 0; i < 8; ++i) PushU16BE(buf, 0xFFFF);                   // texNoIndices[8]
    PushU16BE(buf, 0xFFFF);                                              // fontNoIndex
    for (int i = 0; i < 4; ++i) PushU16BE(buf, 0xFFFF);                   // tevKColorIndices[4]
    for (int i = 0; i < 16; ++i) PushU8(buf, 0);                          // tevKColorSel[16]
    for (int i = 0; i < 16; ++i) PushU8(buf, 0);                          // tevKAlphaSel[16]
    for (int i = 0; i < 16; ++i) PushU16BE(buf, 0xFFFF);                  // tevOrderIndices[16]
    for (int i = 0; i < 4; ++i) PushU16BE(buf, static_cast<uint16_t>(i)); // tevColorIndices[4]
    for (int i = 0; i < 16; ++i) PushU16BE(buf, 0xFFFF);                  // tevStageIndices[16]
    for (int i = 0; i < 16; ++i) PushU16BE(buf, 0xFFFF);                  // tevSwapModeIndices[16]
    for (int i = 0; i < 4; ++i) PushU16BE(buf, 0xFFFF);                   // tevSwapModeTableIndices[4]
    PushU16BE(buf, 0xFFFF);                                              // alphaCompIndex
    PushU16BE(buf, 0xFFFF);                                              // blendIndex
    PushU16BE(buf, 0xFFFF);                                              // reservedE6

    // MatIndices payload (2 bytes)
    PushU16BE(buf, 0);

    // TexNumbers payload (2 bytes)
    PushU16BE(buf, 42);

    // TevColors payload (8 bytes: 4 x s16)
    PushU16BE(buf, static_cast<uint16_t>(-10));
    PushU16BE(buf, static_cast<uint16_t>(20));
    PushU16BE(buf, static_cast<uint16_t>(-30));
    PushU16BE(buf, static_cast<uint16_t>(40));

    // Patch MAT1 size
    uint32_t matSize = static_cast<uint32_t>(buf.size() - matStart);
    buf[matStart + 4] = static_cast<uint8_t>((matSize >> 24) & 0xFF);
    buf[matStart + 5] = static_cast<uint8_t>((matSize >> 16) & 0xFF);
    buf[matStart + 6] = static_cast<uint8_t>((matSize >> 8) & 0xFF);
    buf[matStart + 7] = static_cast<uint8_t>(matSize & 0xFF);

    // 5. PAN2 Block (0x48 bytes)
    PushU32BE(buf, 0x50414E32); // 'PAN2'
    PushU32BE(buf, 0x48);
    PushU16BE(buf, 1);          // connectParent
    PushU16BE(buf, 2);          // userFlags
    PushU8(buf, 1);             // visible
    PushU8(buf, 0);             // basePosition
    PushU16BE(buf, 0);          // reserved0E
    PushU64BE(buf, 0x123456789ABCDEF0ULL); // infoTag
    PushU64BE(buf, 0x0FEDCBA987654321ULL); // userInfoTag
    PushFloatBE(buf, 10.0f);    // width
    PushFloatBE(buf, 20.0f);    // height
    PushFloatBE(buf, 1.0f);     // scaleX
    PushFloatBE(buf, 2.0f);     // scaleY
    PushFloatBE(buf, 0.0f);     // rotateX
    PushFloatBE(buf, 0.0f);     // rotateY
    PushFloatBE(buf, 45.0f);    // rotateZ
    PushFloatBE(buf, 100.0f);   // translateX
    PushFloatBE(buf, 200.0f);   // translateY
    PushU32BE(buf, 0);          // reserved44

    // 6. BGN1 Block (8 bytes)
    PushU32BE(buf, 0x42474E31); // 'BGN1'
    PushU32BE(buf, 8);

    // 7. PIC2 Block (0x80 bytes)
    PushU32BE(buf, 0x50494332); // 'PIC2'
    PushU32BE(buf, 0x80);
    // Pane info in PIC2
    PushU32BE(buf, 0x50414E32);
    PushU32BE(buf, 0x48);
    PushU16BE(buf, 1); PushU16BE(buf, 2);
    PushU8(buf, 1); PushU8(buf, 0); PushU16BE(buf, 0);
    PushU64BE(buf, 0x1111222233334444ULL);
    PushU64BE(buf, 0x5555666677778888ULL);
    PushFloatBE(buf, 100.0f); PushFloatBE(buf, 100.0f);
    PushFloatBE(buf, 1.0f); PushFloatBE(buf, 1.0f);
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f);
    PushFloatBE(buf, 50.0f); PushFloatBE(buf, 50.0f);
    PushU32BE(buf, 0);
    // Picture parameters (0x30 bytes)
    PushU16BE(buf, 0);          // reserved00
    PushU16BE(buf, 1);          // materialNum
    PushU16BE(buf, 0);          // materialIndex
    PushU16BE(buf, 0);          // reserved06
    for (int i = 0; i < 4; ++i) PushU16BE(buf, static_cast<uint16_t>(i));
    for (int i = 0; i < 4; ++i) {
        PushU16BE(buf, static_cast<uint16_t>(i * 10)); // corner x
        PushU16BE(buf, static_cast<uint16_t>(i * 20)); // corner y
    }
    for (int i = 0; i < 4; ++i) {
        PushU8(buf, 255); PushU8(buf, 255); PushU8(buf, 255); PushU8(buf, 255);
    }

    // 8. TBX2 Block (0x70 bytes + text)
    uint32_t tbxStart = static_cast<uint32_t>(buf.size());
    PushU32BE(buf, 0x54425832); // 'TBX2'
    PushU32BE(buf, 0);          // size placeholder
    // Pane info in TBX2
    PushU32BE(buf, 0x50414E32);
    PushU32BE(buf, 0x48);
    PushU16BE(buf, 1); PushU16BE(buf, 2);
    PushU8(buf, 1); PushU8(buf, 0); PushU16BE(buf, 0);
    PushU64BE(buf, 0); PushU64BE(buf, 0);
    PushFloatBE(buf, 200.0f); PushFloatBE(buf, 50.0f);
    PushFloatBE(buf, 1.0f); PushFloatBE(buf, 1.0f);
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f);
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f);
    PushU32BE(buf, 0);
    // Textbox parameters (0x20 bytes)
    PushU16BE(buf, 0); PushU16BE(buf, 0);
    PushU16BE(buf, 0);          // materialNum
    PushU16BE(buf, static_cast<uint16_t>(2));  // charSpace
    PushU16BE(buf, static_cast<uint16_t>(4));  // lineSpace
    PushU16BE(buf, 16);         // fontSizeX
    PushU16BE(buf, 16);         // fontSizeY
    PushU8(buf, 0); PushU8(buf, 0);
    PushU32BE(buf, 0xFFFFFFFF); // charColor
    PushU32BE(buf, 0xFF0000FF); // gradColor
    PushU8(buf, 1);             // connected
    PushU8(buf, 0); PushU8(buf, 0); PushU8(buf, 0);
    PushU16BE(buf, 11);         // textLength
    PushU16BE(buf, 0);
    // Text string
    std::string text = "Hello World";
    for (char c : text) PushU8(buf, static_cast<uint8_t>(c));
    PushU8(buf, 0);
    while ((buf.size() - tbxStart) % 4 != 0) PushU8(buf, 0);

    uint32_t tbxSize = static_cast<uint32_t>(buf.size() - tbxStart);
    buf[tbxStart + 4] = static_cast<uint8_t>((tbxSize >> 24) & 0xFF);
    buf[tbxStart + 5] = static_cast<uint8_t>((tbxSize >> 16) & 0xFF);
    buf[tbxStart + 6] = static_cast<uint8_t>((tbxSize >> 8) & 0xFF);
    buf[tbxStart + 7] = static_cast<uint8_t>(tbxSize & 0xFF);

    // 9. WIN2 Block (0x90 bytes)
    PushU32BE(buf, 0x57494E32); // 'WIN2'
    PushU32BE(buf, 0x90);
    // Pane info in WIN2
    PushU32BE(buf, 0x50414E32);
    PushU32BE(buf, 0x48);
    PushU16BE(buf, 0); PushU16BE(buf, 0);
    PushU8(buf, 1); PushU8(buf, 0); PushU16BE(buf, 0);
    PushU64BE(buf, 0); PushU64BE(buf, 0);
    PushFloatBE(buf, 300.0f); PushFloatBE(buf, 200.0f);
    PushFloatBE(buf, 1.0f); PushFloatBE(buf, 1.0f);
    PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f); PushFloatBE(buf, 0.0f);
    PushFloatBE(buf, 10.0f); PushFloatBE(buf, 10.0f);
    PushU32BE(buf, 0);
    // Window parameters (0x40 bytes)
    for (int i = 0; i < 4; ++i) PushU32BE(buf, 0); // frameTextures[4]
    for (int i = 0; i < 4; ++i) PushU16BE(buf, static_cast<uint16_t>(i)); // frameMaterialIndices[4]
    PushU8(buf, 1); // wrapMode
    PushU8(buf, 0); // reserved19
    PushU16BE(buf, 10); // contentX
    PushU16BE(buf, 10); // contentY
    PushU16BE(buf, 280); // contentWidth
    PushU16BE(buf, 180); // contentHeight
    PushU16BE(buf, 1); // materialNum
    PushU16BE(buf, 0); // contentsMaterialIndex
    PushU16BE(buf, 0); // reserved26
    for (int i = 0; i < 4; ++i) PushU16BE(buf, static_cast<uint16_t>(i)); // frameTextureIDs[4]
    for (int i = 0; i < 4; ++i) PushU32BE(buf, 0xFFFFFFFF); // cornerColors[4]

    // 10. END1 Block (8 bytes)
    PushU32BE(buf, 0x454E4431); // 'END1'
    PushU32BE(buf, 8);

    // 11. EXT1 Block (8 bytes)
    PushU32BE(buf, 0x45585431); // 'EXT1'
    PushU32BE(buf, 8);

    // Align file size to 32 bytes
    while (buf.size() % 32 != 0) {
        PushU8(buf, 0);
    }

    // Patch SCRN fileSize
    uint32_t totalLen = static_cast<uint32_t>(buf.size());
    buf[8] = static_cast<uint8_t>((totalLen >> 24) & 0xFF);
    buf[9] = static_cast<uint8_t>((totalLen >> 16) & 0xFF);
    buf[10] = static_cast<uint8_t>((totalLen >> 8) & 0xFF);
    buf[11] = static_cast<uint8_t>(totalLen & 0xFF);

    return buf;
}

} // anonymous namespace

int main()
{
    std::cout << "Starting test_blo...\n";

    esfa::interface::Registry registry;
    gcesfa::formats::RegisterBlo(registry);

    std::filesystem::path tempDir = "./scratch_test_blo";
    std::filesystem::create_directories(tempDir);
    std::filesystem::path testFile = tempDir / "test_screen.blo";
    std::filesystem::path roundtripFile = tempDir / "test_screen_le.blo";

    try {
        // Build synthetic test BLO
        auto bloBytes = BuildTestBloBytes();
        {
            std::ofstream out(testFile, std::ios::binary);
            out.write(reinterpret_cast<const char*>(bloBytes.data()), static_cast<std::streamsize>(bloBytes.size()));
        }

        // Parse Big-Endian BLO
        auto fileStream = std::make_shared<esfa::stream::FileStream>(testFile, esfa::stream::FileMode::Read);
        esfa::interface::AssetMeta meta{"blo", 0, static_cast<uint32_t>(bloBytes.size()), testFile};
        auto boundedStream = std::make_shared<esfa::stream::BoundedStream>(fileStream, meta.offset, meta.size);
        esfa::binary::Reader reader(boundedStream);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        std::any ctx;
        auto parsed = registry.Parse("blo", reader, meta, ctx);
        auto blo = std::static_pointer_cast<gcesfa::formats::BloFile>(parsed);

        // Verify SCRN Header
        assert(blo->header.tag == 0x5343524E);
        assert(blo->header.type == 0x626C6F32);
        assert(blo->blocks.size() == 11);

        // Verify INF1 Block
        assert(blo->blocks[0].kind == gcesfa::formats::BloBlockKind::Inf1);
        assert(blo->blocks[0].inf1.width == 640);
        assert(blo->blocks[0].inf1.height == 480);
        assert(blo->blocks[0].inf1.color[0] == 0xFF);
        assert(blo->blocks[0].inf1.color[1] == 0xAA);

        // Verify TEX1 & FNT1 Blocks
        assert(blo->blocks[1].kind == gcesfa::formats::BloBlockKind::Tex1);
        assert(blo->blocks[1].resRef.count == 1);
        assert(blo->blocks[2].kind == gcesfa::formats::BloBlockKind::Fnt1);
        assert(blo->blocks[2].resRef.count == 1);

        // Verify MAT1 Block
        assert(blo->blocks[3].kind == gcesfa::formats::BloBlockKind::Mat1);
        assert(blo->blocks[3].mat1.materialNum == 1);
        assert(blo->blocks[3].mat1.initData.size() == 1);
        assert(blo->blocks[3].mat1.initData[0].materialMode == 1);
        assert(blo->blocks[3].mat1.initData[0].tevStageNumIndex == 1);
        assert(blo->blocks[3].mat1.matIndices.size() == 1);
        assert(blo->blocks[3].mat1.texNumbers.size() == 1);
        assert(blo->blocks[3].mat1.texNumbers[0] == 42);
        assert(blo->blocks[3].mat1.tevColors.size() == 4);
        assert(blo->blocks[3].mat1.tevColors[0] == -10);
        assert(blo->blocks[3].mat1.tevColors[1] == 20);

        // Verify PAN2 Block
        assert(blo->blocks[4].kind == gcesfa::formats::BloBlockKind::Pan2);
        assert(blo->blocks[4].pan2.connectParent == 1);
        assert(blo->blocks[4].pan2.userFlags == 2);
        assert(blo->blocks[4].pan2.visible == 1);
        assert(blo->blocks[4].pan2.width == 10.0f);
        assert(blo->blocks[4].pan2.height == 20.0f);
        assert(blo->blocks[4].pan2.scaleX == 1.0f);
        assert(blo->blocks[4].pan2.scaleY == 2.0f);
        assert(blo->blocks[4].pan2.rotateZ == 45.0f);
        assert(blo->blocks[4].pan2.translateX == 100.0f);
        assert(blo->blocks[4].pan2.translateY == 200.0f);

        // Verify PIC2 Block
        assert(blo->blocks[6].kind == gcesfa::formats::BloBlockKind::Pic2);
        assert(blo->blocks[6].pic2.materialNum == 1);
        assert(blo->blocks[6].pic2.materialIndex == 0);
        assert(blo->blocks[6].pic2.textureBindingIDs[0] == 0);
        assert(blo->blocks[6].pic2.cornerOffsets[1][0] == 10);
        assert(blo->blocks[6].pic2.cornerOffsets[1][1] == 20);

        // Verify TBX2 Block
        assert(blo->blocks[7].kind == gcesfa::formats::BloBlockKind::Tbx2);
        assert(blo->blocks[7].tbx2.materialNum == 0);
        assert(blo->blocks[7].tbx2.charSpace == 2);
        assert(blo->blocks[7].tbx2.lineSpace == 4);
        assert(blo->blocks[7].tbx2.fontSizeX == 16);
        assert(blo->blocks[7].tbx2.fontSizeY == 16);
        assert(blo->blocks[7].tbx2.charColor == 0xFFFFFFFF);
        assert(blo->blocks[7].tbx2.gradColor == 0xFF0000FF);
        assert(blo->blocks[7].tbx2.connected == 1);
        assert(blo->blocks[7].tbx2.textLength == 11);

        // Verify WIN2 Block
        assert(blo->blocks[8].kind == gcesfa::formats::BloBlockKind::Win2);
        assert(blo->blocks[8].win2.wrapMode == 1);
        assert(blo->blocks[8].win2.contentX == 10);
        assert(blo->blocks[8].win2.contentY == 10);
        assert(blo->blocks[8].win2.contentWidth == 280);
        assert(blo->blocks[8].win2.contentHeight == 180);
        assert(blo->blocks[8].win2.materialNum == 1);
        assert(blo->blocks[8].win2.contentsMaterialIndex == 0);

        // Export to Native Little Endian
        auto outFileStream = std::make_shared<esfa::stream::FileStream>(roundtripFile, esfa::stream::FileMode::Write);
        auto outBounded = std::make_shared<esfa::stream::BoundedStream>(outFileStream, 0, 1024 * 1024);
        esfa::binary::Writer writer(outBounded);
        writer.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("blo", writer, blo, ctx);
        writer.Close();

        auto leFile = ReadFile(roundtripFile);
        uint32_t sigLE = 0;
        std::memcpy(&sigLE, leFile.data(), 4);
        assert(sigLE == 0x5343524E);
        assert(leFile.size() % 32 == 0);
        std::filesystem::remove(testFile);
        std::filesystem::remove(roundtripFile);

        // Test blo1
        std::vector<uint8_t> blo1Bytes;
        PushU32BE(blo1Bytes, 0x5343524E); // 'SCRN'
        PushU32BE(blo1Bytes, 0x626C6F31); // 'blo1'
        PushU32BE(blo1Bytes, 32 + 16 + 8); // fileSize
        PushU32BE(blo1Bytes, 2);          // blockNum: INF1, EXT1
        for (int i = 0; i < 16; ++i) PushU8(blo1Bytes, 0);

        PushU32BE(blo1Bytes, 0x494E4631); // 'INF1'
        PushU32BE(blo1Bytes, 16);
        PushU16BE(blo1Bytes, 640);
        PushU16BE(blo1Bytes, 480);
        PushU8(blo1Bytes, 0xFF); PushU8(blo1Bytes, 0); PushU8(blo1Bytes, 0); PushU8(blo1Bytes, 0xFF);

        PushU32BE(blo1Bytes, 0x45585431); // 'EXT1'
        PushU32BE(blo1Bytes, 8);

        WriteTestFile(testFile, blo1Bytes);
        auto blo1InStream = std::make_shared<esfa::stream::FileStream>(testFile, esfa::stream::FileMode::Read);
        auto blo1Bounded = std::make_shared<esfa::stream::BoundedStream>(blo1InStream, 0, blo1Bytes.size());
        esfa::binary::Reader blo1Reader(blo1Bounded);
        blo1Reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta blo1Meta{"blo", 0, static_cast<uint32_t>(blo1Bytes.size()), testFile};
        auto blo1Parsed = registry.Parse("blo", blo1Reader, blo1Meta, ctx);
        auto blo1 = std::static_pointer_cast<gcesfa::formats::BloFile>(blo1Parsed);
        assert(blo1 != nullptr);
        assert(blo1->header.type == 0x626C6F31);
        assert(blo1->blocks.size() == 2);

        std::filesystem::remove(testFile);
        std::filesystem::remove(tempDir);

        std::cout << "test_blo: Synthetic blo1 and blo2 BLO tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_blo failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
