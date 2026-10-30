/**
 * @file test_ibnk.cpp
 *
 * Test suite for the JAudio2 IBNK instrument bank reader.
 */

#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <vector>

#include "esfa/esfa.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "gcesfa/context.hpp"
#include "gcesfa/formats/audio/ibnk.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;

void PatchU32BE(std::vector<uint8_t>& buf, size_t offset, uint32_t value)
{
    buf[offset + 0] = static_cast<uint8_t>((value >> 24) & 0xFF);
    buf[offset + 1] = static_cast<uint8_t>((value >> 16) & 0xFF);
    buf[offset + 2] = static_cast<uint8_t>((value >> 8) & 0xFF);
    buf[offset + 3] = static_cast<uint8_t>(value & 0xFF);
}

std::vector<uint8_t> BuildTestIbnk()
{
    std::vector<uint8_t> buf;

    PushTagBE(buf, "IBNK");
    const size_t sizeField = buf.size();
    PushU32BE(buf, 0);
    PushU32BE(buf, 7);
    PushU32BE(buf, 1);
    for (int i = 0; i < 0x10; ++i) {
        PushU8(buf, 0);
    }

    const size_t listStart = buf.size();
    PushTagBE(buf, "LIST");
    const size_t chunkSizeField = buf.size();
    PushU32BE(buf, 0);
    PushU32BE(buf, 1);
    const size_t programField = buf.size();
    PushU32BE(buf, 0);

    const size_t programOffset = buf.size();
    PatchU32BE(buf, programField, static_cast<uint32_t>(programOffset));

    PushTagBE(buf, "Inst");
    PushU32BE(buf, 0);
    PushU32BE(buf, 0);
    PushU32BE(buf, 1);

    PushU32BE(buf, 81u << 24);
    PushU32BE(buf, 1);
    PushU32BE(buf, 0x7F000000u);
    PushU32BE(buf, 708);
    PushFloatBE(buf, 1.0f);
    PushFloatBE(buf, 0.5f);

    PatchU32BE(buf, chunkSizeField, static_cast<uint32_t>(buf.size() - listStart - 8));
    PatchU32BE(buf, sizeField, static_cast<uint32_t>(buf.size()));
    return buf;
}

std::shared_ptr<gcesfa::formats::IbnkFile> Parse(const std::vector<uint8_t>& bytes)
{
    esfa::interface::Registry registry;
    gcesfa::formats::RegisterIbnk(registry);

    esfa::Processor processor(registry);
    std::any ctx = gcesfa::GcContext{&registry};
    auto stream = std::make_shared<esfa::stream::MemoryStream>(bytes);
    esfa::interface::AssetMeta meta{"ibnk", 0, static_cast<uint32_t>(bytes.size()), {}};
    return std::dynamic_pointer_cast<gcesfa::formats::IbnkFile>(
        processor.ParseAsset("ibnk", stream, meta, ctx, esfa::bit::Endianness::Big));
}

} // namespace

int main()
{
    const std::vector<uint8_t> bytes = BuildTestIbnk();
    const auto file = Parse(bytes);
    assert(file != nullptr);
    assert(file->header.id == 7);
    assert(file->header.version == 1);
    assert(file->programs.size() == 1);

    const gcesfa::formats::IbnkProgram& program = file->programs[0];
    assert(!program.percussion);
    assert(program.drums.empty());
    assert(program.keyRegions.size() == 1);
    assert(program.keyRegions[0].highKey == 81);
    assert(program.keyRegions[0].waveId == 708);
    assert(program.keyRegions[0].volume == 1.0f);
    assert(program.keyRegions[0].pitch == 0.5f);

    std::cout << "test_ibnk: ok\n";
    return 0;
}
