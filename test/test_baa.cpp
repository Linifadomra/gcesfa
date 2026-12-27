/**
 * @file test_baa.cpp
 *
 * Test suite for JAudio2 BAA audio archive reader and writer.
 */

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "gcesfa/formats/audio/baa.hpp"
#include "gcesfa/utils/endian_utils.hpp"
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

std::vector<uint8_t> BuildTestRarc(
    const std::vector<std::pair<std::string, std::vector<uint8_t>>>& items)
{
    std::vector<uint8_t> buf;
    const uint32_t numFiles = static_cast<uint32_t>(items.size());

    std::vector<uint8_t> stringTable;
    for (char c : std::string("ROOT")) stringTable.push_back(static_cast<uint8_t>(c));
    stringTable.push_back(0);

    std::vector<uint32_t> nameOffsets;
    for (const auto& item : items) {
        nameOffsets.push_back(static_cast<uint32_t>(stringTable.size()));
        for (char c : item.first) stringTable.push_back(static_cast<uint8_t>(c));
        stringTable.push_back(0);
    }
    while (stringTable.size() % 4 != 0) stringTable.push_back(0);

    const uint32_t headerLength = 0x20;
    const uint32_t nodeTableOffset = 0x20;
    const uint32_t fileEntryOffset = nodeTableOffset + 0x10;
    const uint32_t stringTableOffset = fileEntryOffset + numFiles * 0x14;
    const uint32_t stringTableLength = static_cast<uint32_t>(stringTable.size());
    const uint32_t fileDataOffset = (stringTableOffset + stringTableLength + 31u) & ~31u;

    // SArcHeader
    PushU32BE(buf, 0x52415243); // 'RARC'
    PushU32BE(buf, 0);
    PushU32BE(buf, headerLength);
    PushU32BE(buf, fileDataOffset);
    PushU32BE(buf, 0);
    PushU32BE(buf, 0);
    PushU32BE(buf, 0);
    PushU32BE(buf, 0);

    // SArcDataInfo
    PushU32BE(buf, 1);
    PushU32BE(buf, nodeTableOffset);
    PushU32BE(buf, numFiles);
    PushU32BE(buf, fileEntryOffset);
    PushU32BE(buf, stringTableLength);
    PushU32BE(buf, stringTableOffset);
    PushU16BE(buf, static_cast<uint16_t>(numFiles));
    PushU8(buf, 1);
    for (int i = 0; i < 5; ++i) PushU8(buf, 0);

    // ROOT node
    PushU32BE(buf, 0x524F4F54);
    PushU32BE(buf, 0);
    PushU16BE(buf, 0);
    PushU16BE(buf, static_cast<uint16_t>(numFiles));
    PushU32BE(buf, 0);

    // File entries
    uint32_t curDataOffset = 0;
    for (size_t i = 0; i < items.size(); ++i) {
        curDataOffset = (curDataOffset + 31u) & ~31u;
        PushU16BE(buf, static_cast<uint16_t>(i));
        PushU16BE(buf, 0);
        PushU32BE(buf, (0x01u << 24) | (nameOffsets[i] & 0x00FFFFFFu));
        PushU32BE(buf, curDataOffset);
        PushU32BE(buf, static_cast<uint32_t>(items[i].second.size()));
        PushU32BE(buf, 0);
        curDataOffset += static_cast<uint32_t>(items[i].second.size());
    }

    for (uint8_t b : stringTable) PushU8(buf, b);
    while (buf.size() < headerLength + fileDataOffset) PushU8(buf, 0);

    uint32_t writtenData = 0;
    for (const auto& item : items) {
        const uint32_t targetOffset = (writtenData + 31u) & ~31u;
        while (writtenData < targetOffset) { PushU8(buf, 0); ++writtenData; }
        for (uint8_t b : item.second) { PushU8(buf, b); ++writtenData; }
    }
    const uint32_t fileDataLength = (writtenData + 31u) & ~31u;
    while (writtenData < fileDataLength) { PushU8(buf, 0); ++writtenData; }

    const uint32_t totalLen = static_cast<uint32_t>(buf.size());
    buf[4]  = static_cast<uint8_t>((totalLen >> 24) & 0xFF);
    buf[5]  = static_cast<uint8_t>((totalLen >> 16) & 0xFF);
    buf[6]  = static_cast<uint8_t>((totalLen >> 8) & 0xFF);
    buf[7]  = static_cast<uint8_t>(totalLen & 0xFF);
    buf[16] = static_cast<uint8_t>((fileDataLength >> 24) & 0xFF);
    buf[17] = static_cast<uint8_t>((fileDataLength >> 16) & 0xFF);
    buf[18] = static_cast<uint8_t>((fileDataLength >> 8) & 0xFF);
    buf[19] = static_cast<uint8_t>(fileDataLength & 0xFF);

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

        {
            std::vector<uint8_t> fxLine(0x30, 0);
            const size_t fieldOffsets[] = {
                0x04, 0x06, 0x08, 0x0A, 0x0C, 0x0E, 0x10, 0x12, 0x14, 0x16,
                0x1C, 0x1E, 0x20, 0x22, 0x24, 0x26, 0x28, 0x2A, 0x2C, 0x2E,
            };
            for (size_t off : fieldOffsets) {
                fxLine[off] = 0x12;
                fxLine[off + 1] = 0x34;
            }
            fxLine[0] = 0xAB;

            const auto rarc = BuildTestRarc({ {"frvrb", fxLine} });

            const uint32_t commandStreamSize = 4 + 4 + 4 + 4; // magic + tag + arg + terminator
            std::vector<uint8_t> baaBytes;
            PushTagBE(baaBytes, "AA_<");
            PushTagBE(baaBytes, "bfca");
            PushU32BE(baaBytes, commandStreamSize);
            PushTagBE(baaBytes, ">_AA");
            baaBytes.insert(baaBytes.end(), rarc.begin(), rarc.end());

            auto inStream = std::make_shared<esfa::stream::MemoryStream>(baaBytes);
            esfa::binary::Reader reader(inStream);
            reader.SetEndianness(esfa::bit::Endianness::Big);
            esfa::interface::AssetMeta meta{
                "baa", 0, static_cast<uint32_t>(baaBytes.size()), "test_bfca.baa"};

            auto parsed = registry.Parse("baa", reader, meta, ctx);
            auto bfcaBaa = std::static_pointer_cast<gcesfa::formats::BaaFile>(parsed);

            assert(bfcaBaa->payload == rarc);
            auto encode = [&](esfa::bit::Endianness order) {
                auto stream = std::make_shared<esfa::stream::MemoryStream>();
                esfa::binary::Writer writer(stream);
                writer.SetEndianness(order);
                registry.Export("baa", writer, bfcaBaa, ctx);
                writer.Close();
                return stream->GetBuffer();
            };
            const auto swapped = encode(esfa::bit::Endianness::Little);
            assert(swapped.size() == baaBytes.size());
            auto readOffset = [&](size_t offset) {
                assert(offset + 4 <= rarc.size());
                return gcesfa::utils::ReadU32(swapped.data() + commandStreamSize + offset, false);
            };
            const size_t headerLength = readOffset(0x08);
            const size_t fileEntry = headerLength + readOffset(headerLength + 0x0C);
            const size_t child = headerLength + readOffset(0x0C) + readOffset(fileEntry + 0x08);
            assert(child + fxLine.size() <= rarc.size());
            const auto* data = swapped.data() + commandStreamSize + child;
            assert(data[0] == 0xAB);
            for (size_t off : fieldOffsets) {
                assert(data[off] == 0x34 && data[off + 1] == 0x12);
            }
            assert(encode(esfa::bit::Endianness::Big) == baaBytes);

            std::cout << "test_baa: bfca reverb swap test passed.\n";
        }

        std::cout << "test_baa: Synthetic BAA tests passed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << "test_baa failed: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
