/**
 * @file test_plc.cpp
 *
 * Test suite for JSystem polygon code table (PLC) reader and writer.
 */

#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "gcesfa/formats/scene/plc.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;

std::vector<uint8_t> CreateSyntheticPlc()
{
    std::vector<uint8_t> buf;

    PushTagBE(buf, "SPLC");
    PushU16BE(buf, gcesfa::formats::kPlcCodeSize);
    PushU16BE(buf, 1);

    for (uint32_t field = 0; field < 5; ++field) {
        PushU32BE(buf, 0xA0000000u + field);
    }

    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_plc...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterPlc(registry);
        std::any ctx;

        auto syntheticPlc = CreateSyntheticPlc();
        auto plcInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticPlc);
        esfa::binary::Reader plcReader(plcInStream);
        plcReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta plcMeta{
            "plc", 0, static_cast<uint32_t>(syntheticPlc.size()), "test.plc"};
        auto parsedPlc = registry.Parse("plc", plcReader, plcMeta, ctx);
        assert(parsedPlc != nullptr);

        auto plc = std::static_pointer_cast<gcesfa::formats::PlcFile>(parsedPlc);
        assert(plc->header.magic == gcesfa::formats::kPlcMagic);
        assert(plc->header.codeSize == gcesfa::formats::kPlcCodeSize);
        assert(plc->header.entryCount == 1);
        assert(plc->entries.size() == 1);
        assert(plc->entries[0].code0 == 0xA0000000u);
        assert(plc->entries[0].code4 == 0xA0000004u);

        auto plcOutStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer plcWriter(plcOutStream);
        plcWriter.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("plc", plcWriter, plc, ctx);
        plcWriter.Close();

        const auto& exportedPlcBytes = plcOutStream->GetBuffer();
        assert(!exportedPlcBytes.empty());
        assert(exportedPlcBytes.size() == syntheticPlc.size());

        std::cout << "test_plc: Synthetic PLC tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_plc failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
