/**
 * @file test_jpc.cpp
 *
 * Test suite for Nintendo JSystem JPC particle container and JPA particle formats in GCESFA.
 */

#include <cassert>
#include <cmath>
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
#include "gcesfa/formats/effects/jpc.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;

void PushF32BE(std::vector<uint8_t>& buf, float value)
{
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    PushU32BE(buf, bits);
}

void PushS16BE(std::vector<uint8_t>& buf, int16_t value)
{
    PushU16BE(buf, static_cast<uint16_t>(value));
}

void PushBlock(std::vector<uint8_t>& out, const char* tag, const std::vector<uint8_t>& payload)
{
    PushTagBE(out, tag);
    PushU32BE(out, static_cast<uint32_t>(8 + payload.size()));
    out.insert(out.end(), payload.begin(), payload.end());
}

// BEM1 full 0x7C-byte emitter dynamics block.
std::vector<uint8_t> BuildBem1Payload()
{
    std::vector<uint8_t> p;
    PushU32BE(p, 0x0000000Au);          // flags
    PushU32BE(p, 0xCAFEBABEu);          // resUserWork
    PushF32BE(p, 1.0f); PushF32BE(p, 2.0f); PushF32BE(p, 3.0f);   // emitterScale
    PushF32BE(p, 4.0f); PushF32BE(p, 5.0f); PushF32BE(p, 6.0f);   // emitterTranslate
    PushF32BE(p, 7.0f); PushF32BE(p, 8.0f); PushF32BE(p, 9.0f);   // emitterDirection
    for (int i = 0; i < 13; ++i) {
        PushF32BE(p, static_cast<float>(10 + i));                 // velocity/rate/volume scalars
    }
    PushS16BE(p, 100); PushS16BE(p, 200); PushS16BE(p, 300);      // emitterRot
    PushS16BE(p, 600);                                            // maxFrame
    PushS16BE(p, 10);                                             // startFrame
    PushS16BE(p, 120);                                            // lifeTime
    PushU16BE(p, 0x0102);                                         // volumeSize
    PushU16BE(p, 0x0003);                                         // divNumber
    PushU8(p, 7);                                                 // rateStep
    PushU8(p, 0xAA); PushU8(p, 0xBB); PushU8(p, 0xCC);            // padding
    assert(p.size() == 0x74);
    return p;
}

// FLD1 full 0x44-byte field block.
std::vector<uint8_t> BuildFld1Payload()
{
    std::vector<uint8_t> p;
    PushU32BE(p, 0x00000001u);                                   // flags (gravity)
    PushF32BE(p, 0.5f); PushF32BE(p, 1.5f); PushF32BE(p, 2.5f);  // pos
    PushF32BE(p, 0.0f); PushF32BE(p, 1.0f); PushF32BE(p, 0.0f);  // dir
    PushF32BE(p, 3.25f);                                         // mag
    PushF32BE(p, 0.25f);                                         // magRndm
    PushF32BE(p, 9.0f);                                          // val1
    PushF32BE(p, 1.0f);                                          // fadeInTime
    PushF32BE(p, 2.0f);                                          // fadeOutTime
    PushF32BE(p, 0.0f);                                          // enTime
    PushF32BE(p, 100.0f);                                        // disTime
    PushU8(p, 5);                                                // cycle
    PushU8(p, 0); PushU8(p, 0); PushU8(p, 0); // padding
    assert(p.size() == 0x3C);
    return p;
}

// KFA1 keyframe block with 3 keys (0x0C header + 3 * 16 bytes).
std::vector<uint8_t> BuildKfa1Payload()
{
    std::vector<uint8_t> p;
    PushU8(p, 0x0B);                                   // keyType
    PushU8(p, 3);                                      // keyNum
    PushU8(p, 0);                                      // field0A
    PushU8(p, 1);                                      // isLoop
    for (int i = 0; i < 3; ++i) {
        PushF32BE(p, static_cast<float>(i * 30));      // frame
        PushF32BE(p, static_cast<float>(i + 1));       // value
        PushF32BE(p, 0.1f);                            // in tangent
        PushF32BE(p, 0.2f);                            // out tangent
    }
    assert(p.size() == 4 + 3 * 16);
    return p;
}

// BSP1 0x40-byte base shape block with a 2-entry environment colour table at 0x34.
std::vector<uint8_t> BuildBsp1Payload()
{
    std::vector<uint8_t> p;
    PushU32BE(p, 0x06818802u);                                // flags
    PushS16BE(p, 0x0000);                                     // prmClrAnmOffset (none)
    PushS16BE(p, 0x0034);                                     // envClrAnmOffset
    PushF32BE(p, 16.0f);                                      // baseSizeX
    PushF32BE(p, 16.0f);                                      // baseSizeY
    PushU16BE(p, 0x0006);                                     // blendModeCfg
    PushU8(p, 0x03);                                          // alphaCompareCfg
    PushU8(p, 0x10);                                          // alphaRef0
    PushU8(p, 0x20);                                          // alphaRef1
    PushU8(p, 0x11);                                          // zModeCfg
    PushU8(p, 0x01);                                          // texFlg
    PushU8(p, 0x00);                                          // texAnmKeyNum
    PushU8(p, 0x05);                                          // texIdx
    PushU8(p, 0x48);                                          // clrFlg (env animation enabled)
    PushU8(p, 0x00);                                          // prmAnmKeyNum
    PushU8(p, 0x02);                                          // envAnmKeyNum
    PushS16BE(p, 0x3FC0);                                     // clrAnmFrmMax
    PushU8(p, 1); PushU8(p, 2); PushU8(p, 3); PushU8(p, 4);   // prmColor
    PushU8(p, 5); PushU8(p, 6); PushU8(p, 7); PushU8(p, 8);   // envColor
    PushU8(p, 0);                                             // anmRndm
    PushU8(p, 0);                                             // clrAnmRndmMask
    PushU8(p, 0);                                             // texAnmRndmMask
    PushU8(p, 0); PushU8(p, 0); PushU8(p, 0);                 // headerPadding
    assert(p.size() == 0x2C);
    // Environment colour animation keys at 0x34.
    PushS16BE(p, 0);  PushU8(p, 113); PushU8(p, 95); PushU8(p, 134); PushU8(p, 255);
    PushS16BE(p, 30); PushU8(p, 108); PushU8(p, 69); PushU8(p, 83);  PushU8(p, 255);
    assert(p.size() == 0x38);
    return p;
}

// ESP1 full 0x60-byte extra shape block.
std::vector<uint8_t> BuildEsp1Payload()
{
    std::vector<uint8_t> p;
    PushU32BE(p, 0x00010001u);                          // flags
    for (int i = 0; i < 7; ++i) {
        PushF32BE(p, static_cast<float>(i + 1));        // scale timings/values
    }
    PushS16BE(p, 2); PushS16BE(p, 3);                   // scaleAnmCycleX/Y
    for (int i = 0; i < 13; ++i) {
        PushF32BE(p, static_cast<float>(i + 1) * 0.5f); // alpha/rotation values
    }
    assert(p.size() == 0x58);
    return p;
}

// SSP1 full 0x48-byte child shape block.
std::vector<uint8_t> BuildSsp1Payload()
{
    std::vector<uint8_t> p;
    PushU32BE(p, 0x00010001u);                                   // flags
    for (int i = 0; i < 10; ++i) {
        PushF32BE(p, static_cast<float>(i) * 0.25f);
    }
    PushU8(p, 10); PushU8(p, 20); PushU8(p, 30); PushU8(p, 255); // prmColor
    PushU8(p, 40); PushU8(p, 50); PushU8(p, 60); PushU8(p, 255); // envColor
    PushF32BE(p, 0.75f);                                         // timing
    PushS16BE(p, 90);                                            // life
    PushS16BE(p, 3);                                             // rate
    PushU8(p, 2);                                                // step
    PushU8(p, 4);                                                // texIdx
    PushS16BE(p, -7);                                            // rotSpeed
    assert(p.size() == 0x40);
    return p;
}

// ETX1 full 0x28-byte external texture shape block.
std::vector<uint8_t> BuildEtx1Payload()
{
    std::vector<uint8_t> p;
    PushU32BE(p, 0x00000101u);                      // flags
    for (int i = 0; i < 6; ++i) {
        PushF32BE(p, static_cast<float>(i) + 0.5f); // indTexMtx
    }
    PushU8(p, static_cast<uint8_t>(-3));            // expScale
    PushU8(p, 1);                                   // indTexIdx
    PushU8(p, 2);                                   // secTexIdx
    PushU8(p, 0);                                   // padding
    assert(p.size() == 0x20);
    return p;
}

// TDB1 two texture indices (payload padded to 4 bytes).
std::vector<uint8_t> BuildTdb1Payload()
{
    std::vector<uint8_t> p;
    PushU16BE(p, 1);
    PushU16BE(p, 2);
    assert(p.size() == 4);
    return p;
}

std::vector<uint8_t> CreateSyntheticJpa()
{
    std::vector<uint8_t> buf;

    // Standalone JPA Resource Header (8 bytes).
    PushU16BE(buf, 0x1234);             // resourceId
    PushU16BE(buf, 8);                  // numBlocks
    PushU8(buf, 1);                     // fieldBlockNum
    PushU8(buf, 1);                     // keyBlockNum
    PushU8(buf, 2);                     // tdb1Num
    PushU8(buf, 0);                     // padding

    PushBlock(buf, "BEM1", BuildBem1Payload());
    PushBlock(buf, "FLD1", BuildFld1Payload());
    PushBlock(buf, "KFA1", BuildKfa1Payload());
    PushBlock(buf, "BSP1", BuildBsp1Payload());
    PushBlock(buf, "ESP1", BuildEsp1Payload());
    PushBlock(buf, "SSP1", BuildSsp1Payload());
    PushBlock(buf, "ETX1", BuildEtx1Payload());
    PushBlock(buf, "TDB1", BuildTdb1Payload());

    return buf;
}

std::vector<uint8_t> CreateSyntheticJpc()
{
    std::vector<uint8_t> buf;

    // 1. Header (16 bytes).
    PushTagBE(buf, "JPAC");
    PushTagBE(buf, "2-10");
    PushU16BE(buf, 1);                  // numParticles
    PushU16BE(buf, 1);                  // numTextures
    PushU32BE(buf, 0);                  // texOffset placeholder

    // 2. Particle 0.
    PushU16BE(buf, 0x0100);             // resourceId
    PushU16BE(buf, 2);                  // numBlocks
    PushU8(buf, 0);                     // fieldBlockNum
    PushU8(buf, 0);                     // keyBlockNum
    PushU8(buf, 0);                     // tdb1Num
    PushU8(buf, 0);                     // padding

    PushBlock(buf, "BEM1", BuildBem1Payload());
    PushBlock(buf, "BSP1", BuildBsp1Payload());

    // 3. Align particle section to 32 bytes for texOffset.
    while (buf.size() % 32 != 0) {
        PushU8(buf, 0x00);
    }
    const uint32_t texOffset = static_cast<uint32_t>(buf.size());
    buf[12] = static_cast<uint8_t>((texOffset >> 24) & 0xFF);
    buf[13] = static_cast<uint8_t>((texOffset >> 16) & 0xFF);
    buf[14] = static_cast<uint8_t>((texOffset >> 8) & 0xFF);
    buf[15] = static_cast<uint8_t>(texOffset & 0xFF);

    // 4. Texture 0 (TEX1 block).
    PushTagBE(buf, "TEX1");
    PushU32BE(buf, 64);                 // block size
    PushU32BE(buf, 0);                  // flags
    const char name[20] = "particle_tex.bti";
    for (int i = 0; i < 20; ++i) {
        PushU8(buf, static_cast<uint8_t>(name[i]));
    }
    for (int i = 0; i < 32; ++i) {
        PushU8(buf, static_cast<uint8_t>(i + 0x80));
    }

    return buf;
}

bool Near(float a, float b)
{
    return std::fabs(a - b) < 1e-5f;
}

std::vector<uint8_t> CreateSyntheticJpc100()
{
    std::vector<uint8_t> buf;

    // 1. Header (32 bytes = 0x20)
    PushTagBE(buf, "JPAC");
    PushTagBE(buf, "1-00");
    PushU16BE(buf, 1); // numParticles = 1
    PushU16BE(buf, 1); // numTextures = 1
    PushU32BE(buf, 0); // reserved
    for (int i = 0; i < 16; ++i) {
        PushU8(buf, 0x00);
    }

    // 2. Particle 0 (JEFFjpa1 block, 32 bytes header)
    PushTagBE(buf, "JEFF");
    PushTagBE(buf, "jpa1");
    PushU32BE(buf, 32 + 32); // header (32) + BEM1 (32) = 64 bytes total particle size
    PushU16BE(buf, 0);       // flags
    PushU16BE(buf, 1);       // numBlocks = 1
    PushU16BE(buf, 0x0200);  // resourceId
    for (int i = 0; i < 14; ++i) {
        PushU8(buf, 0x00);   // padding to 32 bytes
    }

    // 2a. BEM1 block
    PushTagBE(buf, "BEM1");
    PushU32BE(buf, 32);
    for (int i = 0; i < 24; ++i) {
        PushU8(buf, static_cast<uint8_t>(i + 5));
    }

    // 3. Texture 0 (TEX1 block) follows immediately
    PushTagBE(buf, "TEX1");
    PushU32BE(buf, 64);
    PushU32BE(buf, 0);
    const char name[20] = "p2_particle.bti";
    for (int i = 0; i < 20; ++i) {
        PushU8(buf, static_cast<uint8_t>(name[i]));
    }
    for (int i = 0; i < 32; ++i) {
        PushU8(buf, static_cast<uint8_t>(i + 0x20));
    }

    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_jpc...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterJpc(registry);
        gcesfa::formats::RegisterJpa(registry);
        std::any ctx;

        // 1. Standalone JPA parsing and export.
        {
            auto syntheticJpa = CreateSyntheticJpa();
            auto jpaInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticJpa);
            esfa::binary::Reader jpaReader(jpaInStream);
            jpaReader.SetEndianness(esfa::bit::Endianness::Big);

            esfa::interface::AssetMeta jpaMeta{"jpa", 0, static_cast<uint32_t>(syntheticJpa.size()), "fire.jpa"};
            auto parsedJpa = registry.Parse("jpa", jpaReader, jpaMeta, ctx);
            assert(parsedJpa != nullptr);

            auto jpa = std::static_pointer_cast<gcesfa::formats::JpaFile>(parsedJpa);
            assert(jpa->resource.resourceId == 0x1234);
            assert(jpa->resource.fieldBlockNum == 1);
            assert(jpa->resource.keyBlockNum == 1);
            assert(jpa->resource.tdb1Num == 2);
            assert(jpa->resource.blocks.size() == 8);

            // BEM1
            const auto& bem1 = jpa->resource.blocks[0];
            assert(bem1.kind == gcesfa::formats::JpaBlockKind::Bem1);
            assert(bem1.tag == 0x42454D31);
            assert(bem1.size == 0x7C);
            assert(bem1.bem1.flags == 0x0000000Au);
            assert(bem1.bem1.resUserWork == 0xCAFEBABEu);
            assert(Near(bem1.bem1.emitterScale[0], 1.0f));
            assert(Near(bem1.bem1.emitterScale[2], 3.0f));
            assert(Near(bem1.bem1.initialVelOmni, 10.0f));
            assert(Near(bem1.bem1.momentRndm, 22.0f));
            assert(bem1.bem1.emitterRot[2] == 300);
            assert(bem1.bem1.maxFrame == 600);
            assert(bem1.bem1.startFrame == 10);
            assert(bem1.bem1.lifeTime == 120);
            assert(bem1.bem1.volumeSize == 0x0102);
            assert(bem1.bem1.divNumber == 0x0003);
            assert(bem1.bem1.rateStep == 7);
            assert(bem1.bem1.padding[0] == 0xAA && bem1.bem1.padding[2] == 0xCC);

            // FLD1
            const auto& fld1 = jpa->resource.blocks[1];
            assert(fld1.kind == gcesfa::formats::JpaBlockKind::Fld1);
            assert(fld1.size == 0x44);
            assert(fld1.fld1.flags == 1);
            assert(Near(fld1.fld1.pos[2], 2.5f));
            assert(Near(fld1.fld1.dir[1], 1.0f));
            assert(Near(fld1.fld1.mag, 3.25f));
            assert(Near(fld1.fld1.disTime, 100.0f));
            assert(fld1.fld1.cycle == 5);

            // KFA1
            const auto& kfa1 = jpa->resource.blocks[2];
            assert(kfa1.kind == gcesfa::formats::JpaBlockKind::Kfa1);
            assert(kfa1.size == 8 + 4 + 3 * 16);
            assert(kfa1.kfa1.keyType == 0x0B);
            assert(kfa1.kfa1.keyNum == 3);
            assert(kfa1.kfa1.isLoop == 1);
            assert(kfa1.kfa1.keys.size() == 3);
            assert(Near(kfa1.kfa1.keys[2][0], 60.0f));
            assert(Near(kfa1.kfa1.keys[2][1], 3.0f));

            // BSP1 (with environment colour table)
            const auto& bsp1 = jpa->resource.blocks[3];
            assert(bsp1.kind == gcesfa::formats::JpaBlockKind::Bsp1);
            assert(bsp1.size == 0x40);
            assert(bsp1.bsp1.flags == 0x06818802u);
            assert(bsp1.bsp1.envClrAnmOffset == 0x34);
            assert(Near(bsp1.bsp1.baseSizeX, 16.0f));
            assert(bsp1.bsp1.alphaRef0 == 0x10 && bsp1.bsp1.alphaRef1 == 0x20);
            assert(bsp1.bsp1.texIdx == 0x05);
            assert(bsp1.bsp1.clrFlg == 0x48);
            assert(bsp1.bsp1.envAnmKeyNum == 2);
            assert(bsp1.bsp1.prmColor[3] == 4);
            assert(bsp1.bsp1.envClrAnm.size() == 2);
            assert(bsp1.bsp1.envClrAnm[0].index == 0);
            assert(bsp1.bsp1.envClrAnm[0].color[0] == 113);
            assert(bsp1.bsp1.envClrAnm[1].index == 30);
            assert(bsp1.bsp1.envClrAnm[1].color[3] == 255);

            // ESP1
            const auto& esp1 = jpa->resource.blocks[4];
            assert(esp1.kind == gcesfa::formats::JpaBlockKind::Esp1);
            assert(esp1.size == 0x60);
            assert(esp1.esp1.flags == 0x00010001u);
            assert(Near(esp1.esp1.scaleInTiming, 1.0f));
            assert(esp1.esp1.scaleAnmCycleX == 2 && esp1.esp1.scaleAnmCycleY == 3);
            assert(Near(esp1.esp1.rotateDirection, 6.5f));

            // SSP1
            const auto& ssp1 = jpa->resource.blocks[5];
            assert(ssp1.kind == gcesfa::formats::JpaBlockKind::Ssp1);
            assert(ssp1.size == 0x48);
            assert(ssp1.ssp1.prmColor[2] == 30);
            assert(ssp1.ssp1.envColor[0] == 40);
            assert(Near(ssp1.ssp1.timing, 0.75f));
            assert(ssp1.ssp1.life == 90 && ssp1.ssp1.rate == 3);
            assert(ssp1.ssp1.step == 2 && ssp1.ssp1.texIdx == 4);
            assert(ssp1.ssp1.rotSpeed == -7);

            // ETX1
            const auto& etx1 = jpa->resource.blocks[6];
            assert(etx1.kind == gcesfa::formats::JpaBlockKind::Etx1);
            assert(etx1.size == 0x28);
            assert(etx1.etx1.expScale == -3);
            assert(etx1.etx1.indTexIdx == 1 && etx1.etx1.secTexIdx == 2);
            assert(Near(etx1.etx1.indTexMtx[1][2], 5.5f));

            // TDB1
            const auto& tdb1 = jpa->resource.blocks[7];
            assert(tdb1.kind == gcesfa::formats::JpaBlockKind::Tdb1);
            assert(tdb1.size == 0x0C);
            assert(tdb1.tdb1.indices.size() == 2);
            assert(tdb1.tdb1.indices[0] == 1 && tdb1.tdb1.indices[1] == 2);

            // JPA export preserves size.
            auto jpaOutStream = std::make_shared<esfa::stream::MemoryStream>();
            esfa::binary::Writer jpaWriter(jpaOutStream);
            jpaWriter.SetEndianness(esfa::bit::Endianness::Native);
            registry.Export("jpa", jpaWriter, jpa, ctx);
            jpaWriter.Close();
            assert(jpaOutStream->GetBuffer().size() == syntheticJpa.size());
        }

        // 2. Test JPAC2-10 Parsing and Export
        {
            auto syntheticJpc = CreateSyntheticJpc();
            auto jpcInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticJpc);
            esfa::binary::Reader jpcReader(jpcInStream);
            jpcReader.SetEndianness(esfa::bit::Endianness::Big);

            esfa::interface::AssetMeta jpcMeta{"jpc", 0, static_cast<uint32_t>(syntheticJpc.size()), "tp_effects.jpc"};
            auto parsedJpc = registry.Parse("jpc", jpcReader, jpcMeta, ctx);
            assert(parsedJpc != nullptr);

            auto jpc = std::static_pointer_cast<gcesfa::formats::JpcFile>(parsedJpc);
            assert(jpc->magic == 0x4A504143);   // 'JPAC'
            assert(jpc->version == 0x322D3130); // '2-10'
            assert(jpc->particles.size() == 1);
            assert(jpc->particles[0].resourceId == 0x0100);
            assert(jpc->particles[0].blocks.size() == 2);
            assert(jpc->particles[0].blocks[0].kind == gcesfa::formats::JpaBlockKind::Bem1);
            assert(jpc->particles[0].blocks[1].kind == gcesfa::formats::JpaBlockKind::Bsp1);
            assert(Near(jpc->particles[0].blocks[0].bem1.rate, 10.0f));
            assert(jpc->particles[0].blocks[1].bsp1.envClrAnm.size() == 2);

            assert(jpc->textures.size() == 1);
            assert(jpc->textures[0].tag == 0x54455831); // 'TEX1'
            assert(jpc->textures[0].name == "particle_tex.bti");
            assert(jpc->textures[0].data.size() == 32);

            auto jpcOutStream = std::make_shared<esfa::stream::MemoryStream>();
            esfa::binary::Writer jpcWriter(jpcOutStream);
            jpcWriter.SetEndianness(esfa::bit::Endianness::Native);

            registry.Export("jpc", jpcWriter, jpc, ctx);
            jpcWriter.Close();

            const auto& exportedJpcBytes = jpcOutStream->GetBuffer();
            assert(!exportedJpcBytes.empty());
            assert(exportedJpcBytes.size() == syntheticJpc.size());
        }

        // 3. Test JPAC1-00 Parsing and Export
        {
            auto syntheticJpc100 = CreateSyntheticJpc100();
            auto jpcInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticJpc100);
            esfa::binary::Reader jpcReader(jpcInStream);
            jpcReader.SetEndianness(esfa::bit::Endianness::Big);

            esfa::interface::AssetMeta jpcMeta{"jpc", 0, static_cast<uint32_t>(syntheticJpc100.size()), "p2_effects.jpc"};
            auto parsedJpc = registry.Parse("jpc", jpcReader, jpcMeta, ctx);
            assert(parsedJpc != nullptr);

            auto jpc = std::static_pointer_cast<gcesfa::formats::JpcFile>(parsedJpc);
            assert(jpc->magic == 0x4A504143);   // 'JPAC'
            assert(jpc->version == 0x312D3030); // '1-00'
            assert(jpc->particles.size() == 1);
            assert(jpc->particles[0].resourceId == 0x0200);
            assert(jpc->particles[0].blocks.size() == 1);
            assert(jpc->particles[0].blocks[0].tag == 0x42454D31);

            assert(jpc->textures.size() == 1);
            assert(jpc->textures[0].name == "p2_particle.bti");

            auto jpcOutStream = std::make_shared<esfa::stream::MemoryStream>();
            esfa::binary::Writer jpcWriter(jpcOutStream);
            jpcWriter.SetEndianness(esfa::bit::Endianness::Native);

            registry.Export("jpc", jpcWriter, jpc, ctx);
            jpcWriter.Close();

            const auto& exportedJpcBytes = jpcOutStream->GetBuffer();
            assert(!exportedJpcBytes.empty());
            assert(exportedJpcBytes.size() == syntheticJpc100.size());
        }

        std::cout << "test_jpc: Synthetic JPC and JPA tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_jpc failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
