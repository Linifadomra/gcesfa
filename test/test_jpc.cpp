/**
 * @file test_jpc.cpp
 *
 * Test suite for Nintendo JSystem JPC particle container and JPA particle formats in GCESFA.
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
#include "gcesfa/formats/jpc.hpp"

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

void PushTagBE(std::vector<uint8_t>& buf, const char tag[4])
{
    buf.push_back(static_cast<uint8_t>(tag[0]));
    buf.push_back(static_cast<uint8_t>(tag[1]));
    buf.push_back(static_cast<uint8_t>(tag[2]));
    buf.push_back(static_cast<uint8_t>(tag[3]));
}

std::vector<uint8_t> CreateSyntheticJpc()
{
    std::vector<uint8_t> buf;

    // 1. Header (16 bytes = 0x10)
    PushTagBE(buf, "JPAC");
    PushTagBE(buf, "2-10");
    PushU16BE(buf, 1); // numParticles = 1
    PushU16BE(buf, 1); // numTextures = 1
    PushU32BE(buf, 0); // texOffset placeholder

    // 2. Particle 0 (JPA Resource)
    PushU16BE(buf, 0x0100); // resourceId = 0x0100
    PushU16BE(buf, 2);      // numBlocks = 2 (BEM1, BSP1)
    PushU8(buf, 0);         // fieldBlockNum
    PushU8(buf, 0);         // keyBlockNum
    PushU8(buf, 1);         // tdb1Num
    PushU8(buf, 0);         // padding

    // 2a. BEM1 block (Dynamics / Emitter)
    PushTagBE(buf, "BEM1");
    PushU32BE(buf, 32);     // block size = 32
    for (int i = 0; i < 24; ++i) {
        PushU8(buf, static_cast<uint8_t>(i));
    }

    // 2b. BSP1 block (Base Shape)
    PushTagBE(buf, "BSP1");
    PushU32BE(buf, 32);     // block size = 32
    for (int i = 0; i < 24; ++i) {
        PushU8(buf, static_cast<uint8_t>(i + 0x10));
    }

    // 3. Align particle section to 32 bytes for texOffset
    while (buf.size() % 32 != 0) {
        PushU8(buf, 0x00);
    }
    uint32_t texOffset = static_cast<uint32_t>(buf.size());
    buf[12] = static_cast<uint8_t>((texOffset >> 24) & 0xFF);
    buf[13] = static_cast<uint8_t>((texOffset >> 16) & 0xFF);
    buf[14] = static_cast<uint8_t>((texOffset >> 8) & 0xFF);
    buf[15] = static_cast<uint8_t>(texOffset & 0xFF);

    // 4. Texture 0 (TEX1 block)
    PushTagBE(buf, "TEX1");
    PushU32BE(buf, 64);     // block size = 64
    PushU32BE(buf, 0);      // flags = 0
    // 20-byte texture name: "particle_tex.bti\0"
    const char name[20] = "particle_tex.bti";
    for (int i = 0; i < 20; ++i) {
        PushU8(buf, static_cast<uint8_t>(name[i]));
    }
    // 32-byte ResTIMG / texture payload
    for (int i = 0; i < 32; ++i) {
        PushU8(buf, static_cast<uint8_t>(i + 0x80));
    }

    return buf;
}

std::vector<uint8_t> CreateSyntheticJpa()
{
    std::vector<uint8_t> buf;

    // Standalone JPA Resource Header (8 bytes)
    PushU16BE(buf, 0x0042); // resourceId
    PushU16BE(buf, 1);      // numBlocks = 1 (BEM1)
    PushU8(buf, 0);         // fieldBlockNum
    PushU8(buf, 0);         // keyBlockNum
    PushU8(buf, 0);         // tdb1Num
    PushU8(buf, 0);         // padding

    // BEM1 block (32 bytes)
    PushTagBE(buf, "BEM1");
    PushU32BE(buf, 32);
    for (int i = 0; i < 24; ++i) {
        PushU8(buf, static_cast<uint8_t>(i + 1));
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

        // 1. Test JPC Parsing
        auto syntheticJpc = CreateSyntheticJpc();
        auto jpcInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticJpc);
        esfa::binary::Reader jpcReader(jpcInStream);
        jpcReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta jpcMeta{"jpc", 0, static_cast<uint32_t>(syntheticJpc.size()), "effects.jpc"};
        auto parsedJpc = registry.Parse("jpc", jpcReader, jpcMeta, ctx);
        assert(parsedJpc != nullptr);

        auto jpc = std::static_pointer_cast<gcesfa::formats::JpcFile>(parsedJpc);
        assert(jpc->magic == 0x4A504143);   // 'JPAC'
        assert(jpc->version == 0x322D3130); // '2-10'
        assert(jpc->particles.size() == 1);
        assert(jpc->particles[0].resourceId == 0x0100);
        assert(jpc->particles[0].blocks.size() == 2);
        assert(jpc->particles[0].blocks[0].tag == 0x42454D31); // 'BEM1'
        assert(jpc->particles[0].blocks[1].tag == 0x42535031); // 'BSP1'

        assert(jpc->textures.size() == 1);
        assert(jpc->textures[0].tag == 0x54455831); // 'TEX1'
        assert(jpc->textures[0].name == "particle_tex.bti");
        assert(jpc->textures[0].data.size() == 32);

        // 2. Test JPC Export
        auto jpcOutStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer jpcWriter(jpcOutStream);
        jpcWriter.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("jpc", jpcWriter, jpc, ctx);
        jpcWriter.Close();

        const auto& exportedJpcBytes = jpcOutStream->GetBuffer();
        assert(!exportedJpcBytes.empty());
        assert(exportedJpcBytes.size() == syntheticJpc.size());

        // 3. Test Standalone JPA Parsing and Export
        auto syntheticJpa = CreateSyntheticJpa();
        auto jpaInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticJpa);
        esfa::binary::Reader jpaReader(jpaInStream);
        jpaReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta jpaMeta{"jpa", 0, static_cast<uint32_t>(syntheticJpa.size()), "fire.jpa"};
        auto parsedJpa = registry.Parse("jpa", jpaReader, jpaMeta, ctx);
        assert(parsedJpa != nullptr);

        auto jpa = std::static_pointer_cast<gcesfa::formats::JpaFile>(parsedJpa);
        assert(jpa->resource.resourceId == 0x0042);
        assert(jpa->resource.blocks.size() == 1);
        assert(jpa->resource.blocks[0].tag == 0x42454D31);

        auto jpaOutStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer jpaWriter(jpaOutStream);
        jpaWriter.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("jpa", jpaWriter, jpa, ctx);
        jpaWriter.Close();

        const auto& exportedJpaBytes = jpaOutStream->GetBuffer();
        assert(exportedJpaBytes.size() == syntheticJpa.size());

        std::cout << "test_jpc: Synthetic JPC and JPA tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_jpc failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
