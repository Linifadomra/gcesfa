/**
 * @file test_wsys.cpp
 *
 * Test suite for the JAudio2 WSYS wave system reader.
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
#include "gcesfa/formats/audio/wsys.hpp"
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

struct WsysOffsets {
    size_t archive = 0;
    size_t waveCount = 0;
    size_t controlWaveCount = 0;
};

WsysOffsets BuildTestWsys(std::vector<uint8_t>& buf)
{
    WsysOffsets offsets;

    PushTagBE(buf, "WSYS");
    const size_t sizeField = buf.size();
    PushU32BE(buf, 0);
    PushU32BE(buf, 1);
    PushU32BE(buf, 0);
    const size_t bankField = buf.size();
    PushU32BE(buf, 0);
    const size_t ctrlField = buf.size();
    PushU32BE(buf, 0);

    const size_t bankOffset = buf.size();
    PatchU32BE(buf, bankField, static_cast<uint32_t>(bankOffset));
    PushTagBE(buf, "WINF");
    PushU32BE(buf, 1);
    const size_t archiveField = buf.size();
    PushU32BE(buf, 0);

    offsets.archive = buf.size();
    PatchU32BE(buf, archiveField, static_cast<uint32_t>(offsets.archive));
    for (int i = 0; i < 0x70; ++i) {
        PushU8(buf, 0);
    }
    std::memcpy(buf.data() + offsets.archive, "Test.aw", 7);
    offsets.waveCount = buf.size();
    PushU32BE(buf, 1);
    const size_t waveField = buf.size();
    PushU32BE(buf, 0);

    const size_t waveOffset = buf.size();
    PatchU32BE(buf, waveField, static_cast<uint32_t>(waveOffset));
    PushU8(buf, 0);
    PushU8(buf, 0);
    PushU8(buf, 60);
    PushU8(buf, 0);
    PushFloatBE(buf, 32000.0f);
    PushU32BE(buf, 0);
    PushU32BE(buf, 100);
    PushU32BE(buf, 0);
    PushU32BE(buf, 0);
    PushU32BE(buf, 0);
    PushU32BE(buf, 64);
    PushU16BE(buf, 0);
    PushU16BE(buf, 0);

    const size_t ctrlGroupOffset = buf.size();
    PatchU32BE(buf, ctrlField, static_cast<uint32_t>(ctrlGroupOffset));
    PushTagBE(buf, "WBCT");
    PushU32BE(buf, 0);
    PushU32BE(buf, 1);
    const size_t sceneField = buf.size();
    PushU32BE(buf, 0);

    const size_t sceneOffset = buf.size();
    PatchU32BE(buf, sceneField, static_cast<uint32_t>(sceneOffset));
    for (int i = 0; i < 0x0C; ++i) {
        PushU8(buf, 0);
    }
    const size_t ctrlLinkField = buf.size();
    PushU32BE(buf, 0);

    const size_t ctrlOffset = buf.size();
    PatchU32BE(buf, ctrlLinkField, static_cast<uint32_t>(ctrlOffset));
    PushTagBE(buf, "C-DF");
    offsets.controlWaveCount = buf.size();
    PushU32BE(buf, 1);
    const size_t ctrlWaveField = buf.size();
    PushU32BE(buf, 0);

    const size_t ctrlWaveOffset = buf.size();
    PatchU32BE(buf, ctrlWaveField, static_cast<uint32_t>(ctrlWaveOffset));
    PushU32BE(buf, 42);

    PatchU32BE(buf, sizeField, static_cast<uint32_t>(buf.size()));
    return offsets;
}

std::shared_ptr<gcesfa::formats::WsysFile> Parse(const std::vector<uint8_t>& bytes)
{
    esfa::interface::Registry registry;
    gcesfa::formats::RegisterWsys(registry);

    esfa::Processor processor(registry);
    std::any ctx = gcesfa::GcContext{&registry};
    auto stream = std::make_shared<esfa::stream::MemoryStream>(bytes);
    esfa::interface::AssetMeta meta{"wsys", 0, static_cast<uint32_t>(bytes.size()), {}};
    return std::dynamic_pointer_cast<gcesfa::formats::WsysFile>(
        processor.ParseAsset("wsys", stream, meta, ctx, esfa::bit::Endianness::Big));
}

} // namespace

int main()
{
    std::vector<uint8_t> bytes;
    const WsysOffsets offsets = BuildTestWsys(bytes);

    const auto file = Parse(bytes);
    assert(file != nullptr);
    assert(file->header.id == 1);
    assert(file->archives.size() == 1);

    const gcesfa::formats::WsysArchive& archive = file->archives[0];
    assert(archive.name == "Test.aw");
    assert(archive.nameOffset == offsets.archive);
    assert(archive.waveCountOffset == offsets.waveCount);
    assert(archive.ctrlWaveCountOffset == offsets.controlWaveCount);
    assert(archive.waves.size() == 1);
    assert(archive.waves[0].baseKey == 60);
    assert(archive.waves[0].format == 0);
    assert(archive.waves[0].sampleRate == 32000.0f);
    assert(archive.waves[0].sampleCount == 64);

    assert(file->controlWaves.size() == 1);
    const gcesfa::formats::WsysControlWave* mapping = file->FindControlWave(42);
    assert(mapping != nullptr);
    assert(mapping->archive == 0);
    assert(mapping->record == 0);
    assert(file->FindControlWave(43) == nullptr);

    std::cout << "test_wsys: ok\n";
    return 0;
}
