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
#include "gcesfa/formats/j3d/j3d.hpp"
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

/*
J3D material block swapping (MAT2 and MAT3)
*/

constexpr size_t kJ3dHeaderSize = 0x08;

void TestMat3MaterialBlock()
{
    constexpr size_t kInitData  = 0x88;   // J3DMaterialInitData[0x14C]
    constexpr size_t kIndexData = 0x1D4;  // material id (u16)
    constexpr size_t kCullMode  = 0x1D8;  // GXCullMode (u32)
    constexpr size_t kLightData = 0x1DC;  // J3DLightInfo[0x34]
    constexpr size_t kTexNo     = 0x210;  // u16
    constexpr size_t kFogData   = 0x214;  // J3DFogInfo[0x2C]
    constexpr size_t kNbtScale  = 0x240;  // J3DNBTScaleInfo[0x10]
    constexpr size_t kTexMatrix = 0x250;  // J3DTexMtxInfo[0x64]
    constexpr size_t kTevColor  = 0x2B4;  // GXColorS10 (s16 x4)
    constexpr size_t kIndirect  = 0x2BC;  // 3x Mtx23 (6x f32)
    constexpr size_t kNameTable = 0x3F4;  // ResNTAB
    constexpr size_t kBlockEnd  = 0x3FC;

    std::vector<uint8_t> block;
    PushTagBE(block, "MAT3");
    PushU32BE(block, static_cast<uint32_t>(kBlockEnd));
    PushU16BE(block, 1);        // material count
    PushU16BE(block, 0);        // padding
    PushU32BE(block, static_cast<uint32_t>(kInitData));   // 0  MaterialData
    PushU32BE(block, static_cast<uint32_t>(kIndexData));  // 1  IndexData
    PushU32BE(block, static_cast<uint32_t>(kNameTable));  // 2  NameTable
    PushU32BE(block, static_cast<uint32_t>(kIndirect));   // 3  IndirectData
    PushU32BE(block, static_cast<uint32_t>(kCullMode));   // 4  CullMode
    PushU32BE(block, 0);                                  // 5  MaterialColor
    PushU32BE(block, 0);                                  // 6  ColorChannelCount
    PushU32BE(block, 0);                                  // 7  ColorChannelData
    PushU32BE(block, 0);                                  // 8  AmbientColorData
    PushU32BE(block, static_cast<uint32_t>(kLightData));  // 9  LightData
    PushU32BE(block, 0);                                  // 10 TexGenCount
    PushU32BE(block, 0);                                  // 11 TexCoordData
    PushU32BE(block, 0);                                  // 12 TexCoord2Data
    PushU32BE(block, static_cast<uint32_t>(kTexMatrix));  // 13 TexMatrixData
    PushU32BE(block, 0);                                  // 14 TexMatrix2Data
    PushU32BE(block, static_cast<uint32_t>(kTexNo));      // 15 TexNoData
    PushU32BE(block, 0);                                  // 16 TevOrderData
    PushU32BE(block, static_cast<uint32_t>(kTevColor));   // 17 TevColorData
    PushU32BE(block, 0);                                  // 18 TevKColorData
    PushU32BE(block, 0);                                  // 19 TevStageCount
    PushU32BE(block, 0);                                  // 20 TevStageData
    PushU32BE(block, 0);                                  // 21 TevSwapModeData
    PushU32BE(block, 0);                                  // 22 TevSwapModeTable
    PushU32BE(block, static_cast<uint32_t>(kFogData));    // 23 FogData
    PushU32BE(block, 0);                                  // 24 AlphaCompareData
    PushU32BE(block, 0);                                  // 25 BlendData
    PushU32BE(block, 0);                                  // 26 ZModeData
    PushU32BE(block, 0);                                  // 27 ZCompLoc
    PushU32BE(block, 0);                                  // 28 DitherData
    PushU32BE(block, static_cast<uint32_t>(kNbtScale));   // 29 NBTScaleData

    // Init data
    block.resize(kInitData + 0x008);
    PushU16BE(block, 0x1122);
    block.resize(kInitData + 0x0A0);
    PushU8(block, 0x77);        // 0x09C..0x0BC
    block.resize(kInitData + 0x0C0);
    PushU16BE(block, 0x3344);
    block.resize(kInitData + 0x14C);

    // Material id and cull mode
    PushU16BE(block, 0x0042);
    block.resize(kCullMode);
    PushU32BE(block, 0x11223344);

    // J3DLightInfo
    block.resize(kLightData + 0x00);
    PushU32BE(block, 0x00000001);
    block.resize(kLightData + 0x0C);
    PushU32BE(block, 0x00000002);
    block.resize(kLightData + 0x18);
    PushU8(block, 0xAB);
    block.resize(kLightData + 0x1C);
    PushU32BE(block, 0x00000003);
    block.resize(kLightData + 0x28);
    PushU32BE(block, 0x00000004);
    block.resize(kLightData + 0x34);

    // Tex number
    PushU16BE(block, 0x0055);

    // J3DFogInfo
    block.resize(kFogData + 0x00);
    PushU8(block, 0x02);        // mType
    block.resize(kFogData + 0x02);
    PushU16BE(block, 0x1234);   // mCenter
    block.resize(kFogData + 0x04);
    PushU32BE(block, 0x3F800000);
    block.resize(kFogData + 0x18);
    PushU16BE(block, 0x00AA);
    block.resize(kFogData + 0x2C);

    // J3DNBTScaleInfo
    block.resize(kNbtScale + 0x00);
    PushU8(block, 0x01);        // mbHasScale
    block.resize(kNbtScale + 0x04);
    PushU32BE(block, 0x40000000);
    block.resize(kNbtScale + 0x10);

    // J3DTexMtxInfo
    block.resize(kTexMatrix + 0x04);
    PushU32BE(block, 0x00000005);
    block.resize(kTexMatrix + 0x18);
    PushU16BE(block, 0x0099);
    block.resize(kTexMatrix + 0x24);
    PushU32BE(block, 0x00000006);
    block.resize(kTexMatrix + 0x64);

    // TevColor
    PushU16BE(block, 0x0088);
    block.resize(kTevColor + 0x08);

    // Indirect texturing
    block.resize(kIndirect + 0x014);
    PushU32BE(block, 0x00000007);
    block.resize(kIndirect + 0x014 + 2 * 0x1C);
    PushU32BE(block, 0x00000008);
    block.resize(kIndirect + 0x138);

    // Name table (ResNTAB)
    PushU16BE(block, 1);
    PushU16BE(block, 0);
    PushU16BE(block, 0x00BB);
    PushU16BE(block, 0);

    assert(block.size() == kBlockEnd);

    gcesfa::formats::SwapJ3DBlockInPlace(
        0x4D415433u /* 'MAT3' */, block.data() + kJ3dHeaderSize, block.size() - kJ3dHeaderSize);

    assert(block[0x0C] == 0x88);
    assert(block[kInitData + 0x008] == 0x22);
    assert(block[kInitData + 0x0C0] == 0x44);
    assert(block[kInitData + 0x0A0] == 0x77);
    assert(block[kIndexData] == 0x42);
    assert(block[kTexNo] == 0x55);
    assert(block[kTevColor] == 0x88);
    assert(block[kCullMode] == 0x44);
    assert(block[kLightData + 0x00] == 0x01);
    assert(block[kLightData + 0x0C] == 0x02);
    assert(block[kLightData + 0x1C] == 0x03);
    assert(block[kLightData + 0x28] == 0x04);
    assert(block[kLightData + 0x18] == 0xAB);
    assert(block[kFogData + 0x02] == 0x34);
    assert(block[kFogData + 0x04] == 0x00);
    assert(block[kFogData + 0x18] == 0xAA);
    assert(block[kFogData + 0x00] == 0x02);
    assert(block[kNbtScale + 0x04] == 0x00);
    assert(block[kNbtScale + 0x00] == 0x01);
    assert(block[kTexMatrix + 0x04] == 0x05);
    assert(block[kTexMatrix + 0x18] == 0x99);
    assert(block[kTexMatrix + 0x24] == 0x06);
    assert(block[kIndirect + 0x014 + 0 * 0x1C] == 0x07);
    assert(block[kIndirect + 0x014 + 2 * 0x1C] == 0x08);
    assert(block[kNameTable + 0x00] == 0x01);
    assert(block[kNameTable + 0x04] == 0xBB);

    std::cout << "  MAT3 material block swap OK\n";
}

void TestMat2MaterialBlock()
{
    constexpr size_t kInitData  = 0x88;   // J3DMaterialInitData_v21[0x138]
    constexpr size_t kIndexData = 0x1C0;  // material id (u16)
    constexpr size_t kCullMode  = 0x1C4;  // u32
    constexpr size_t kTexMatrix = 0x1C8;  // J3DTexMtxInfo[0x64]
    constexpr size_t kTexNo     = 0x22C;  // u16
    constexpr size_t kTevColor  = 0x230;  // GXColorS10 (s16 x4)
    constexpr size_t kFogData   = 0x23C;  // J3DFogInfo[0x2C]
    constexpr size_t kNbtScale  = 0x268;  // J3DNBTScaleInfo[0x10]
    constexpr size_t kNameTable = 0x278;  // ResNTAB
    constexpr size_t kBlockEnd  = 0x280;

    std::vector<uint8_t> block;
    PushTagBE(block, "MAT2");
    PushU32BE(block, static_cast<uint32_t>(kBlockEnd));
    PushU16BE(block, 1);        // material count
    PushU16BE(block, 0);        // padding
    PushU32BE(block, static_cast<uint32_t>(kInitData));   // 0  MaterialInitData
    PushU32BE(block, static_cast<uint32_t>(kIndexData));  // 1  MaterialID
    PushU32BE(block, static_cast<uint32_t>(kNameTable));  // 2  NameTable
    PushU32BE(block, static_cast<uint32_t>(kCullMode));   // 3  CullMode
    PushU32BE(block, 0);                                  // 4  MaterialColor
    PushU32BE(block, 0);                                  // 5  ColorChannelNum
    PushU32BE(block, 0);                                  // 6  ColorChannelInfo
    PushU32BE(block, 0);                                  // 7  TexGenNum
    PushU32BE(block, 0);                                  // 8  TexCoordInfo
    PushU32BE(block, 0);                                  // 9  TexCoord2Info
    PushU32BE(block, static_cast<uint32_t>(kTexMatrix));  // 10 TexMatrixInfo
    PushU32BE(block, 0);                                  // 11 TexMatrix2Info
    PushU32BE(block, static_cast<uint32_t>(kTexNo));      // 12 TexNo
    PushU32BE(block, 0);                                  // 13 TevOrderInfo
    PushU32BE(block, static_cast<uint32_t>(kTevColor));   // 14 TevColor
    PushU32BE(block, 0);                                  // 15 TevKColor
    PushU32BE(block, 0);                                  // 16 TevStageNum
    PushU32BE(block, 0);                                  // 17 TevStageInfo
    PushU32BE(block, 0);                                  // 18 TevSwapModeInfo
    PushU32BE(block, 0);                                  // 19 TevSwapModeTableInfo
    PushU32BE(block, static_cast<uint32_t>(kFogData));    // 20 FogInfo
    PushU32BE(block, 0);                                  // 21 AlphaCompInfo
    PushU32BE(block, 0);                                  // 22 BlendInfo
    PushU32BE(block, 0);                                  // 23 ZModeInfo
    PushU32BE(block, 0);                                  // 24 ZCompLoc
    PushU32BE(block, 0);                                  // 25 Dither
    PushU32BE(block, static_cast<uint32_t>(kNbtScale));   // 26 NBTScaleInfo

    // Init data
    block.resize(kInitData + 0x008);
    PushU16BE(block, 0x1122);
    block.resize(kInitData + 0x0A0);
    PushU8(block, 0x77);        // 0x088..0x0A8
    block.resize(kInitData + 0x0C0);
    PushU16BE(block, 0x3344);
    block.resize(kInitData + 0x138);

    PushU16BE(block, 0x0042);
    block.resize(kCullMode);
    PushU32BE(block, 0x11223344);
    block.resize(kTexMatrix + 0x04);
    PushU32BE(block, 0x00000005);
    block.resize(kTexMatrix + 0x64);
    PushU16BE(block, 0x0055);
    block.resize(kTevColor);
    PushU16BE(block, 0x0088);
    block.resize(kFogData + 0x02);
    PushU16BE(block, 0x1234);
    block.resize(kNbtScale + 0x04);
    PushU32BE(block, 0x40000000);
    block.resize(kNameTable);
    PushU16BE(block, 1);
    PushU16BE(block, 0);
    PushU16BE(block, 0x00BB);
    PushU16BE(block, 0);

    assert(block.size() == kBlockEnd);

    gcesfa::formats::SwapJ3DBlockInPlace(
        0x4D415432u /* 'MAT2' */, block.data() + kJ3dHeaderSize, block.size() - kJ3dHeaderSize);

    assert(block[kInitData + 0x008] == 0x22);
    assert(block[kInitData + 0x0C0] == 0x44);
    assert(block[kInitData + 0x0A0] == 0x77);
    assert(block[kIndexData] == 0x42);
    assert(block[kCullMode] == 0x44);
    assert(block[kTexMatrix + 0x04] == 0x05);
    assert(block[kTexNo] == 0x55);
    assert(block[kTevColor] == 0x88);
    assert(block[kFogData + 0x02] == 0x34);
    assert(block[kNbtScale + 0x04] == 0x00);
    assert(block[kNameTable + 0x00] == 0x01);
    assert(block[kNameTable + 0x04] == 0xBB);

    std::cout << "  MAT2 material block swap OK\n";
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

        // 5. Test the MAT3 / MAT2 material blocks
        TestMat3MaterialBlock();
        TestMat2MaterialBlock();

        std::cout << "test_bmd: Synthetic BMD and BDL tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_bmd failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
