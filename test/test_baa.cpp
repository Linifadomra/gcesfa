/**
 * @file test_baa.cpp
 *
 * Test suite for JAudio2 BAA audio archive reader and writer.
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
#include "gcesfa/formats/audio/baa.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;

std::vector<uint8_t> CreateSyntheticBaa()
{
    std::vector<uint8_t> buf;
    PushTagBE(buf, "AA_<");
    PushTagBE(buf, ">_AA");
    return buf;
}

} // namespace

int main()
{
    try {
        std::cout << "Starting test_baa...\n";

        esfa::interface::Registry registry;
        gcesfa::formats::RegisterBaa(registry);
        std::any ctx;

        auto syntheticBaa = CreateSyntheticBaa();
        auto baaInStream = std::make_shared<esfa::stream::MemoryStream>(syntheticBaa);
        esfa::binary::Reader baaReader(baaInStream);
        baaReader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta baaMeta{
            "baa", 0, static_cast<uint32_t>(syntheticBaa.size()), "test.baa"};
        auto parsedBaa = registry.Parse("baa", baaReader, baaMeta, ctx);
        assert(parsedBaa != nullptr);

        auto baa = std::static_pointer_cast<gcesfa::formats::BaaFile>(parsedBaa);
        assert(baa->magic == 0x41415F3Cu); // 'AA_<'
        assert(baa->terminator == 0x3E5F4141u); // '>_AA'
        assert(baa->commands.empty());
        assert(baa->payload.empty());

        auto baaOutStream = std::make_shared<esfa::stream::MemoryStream>();
        esfa::binary::Writer baaWriter(baaOutStream);
        baaWriter.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("baa", baaWriter, baa, ctx);
        baaWriter.Close();

        const auto& exportedBaaBytes = baaOutStream->GetBuffer();
        assert(!exportedBaaBytes.empty());
        assert(exportedBaaBytes.size() == syntheticBaa.size());

        std::cout << "test_baa: Synthetic BAA tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_baa failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
