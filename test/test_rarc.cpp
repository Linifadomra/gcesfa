#include <cassert>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>

#include "esfa/esfa.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/bounded_stream.hpp"
#include "esfa/processing/stream/file_stream.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "gcesfa/formats/rarc.hpp"
#include "gcesfa/formats/bti.hpp"
#include "gcesfa/context.hpp"
#include "gcesfa/gcesfa.hpp"

namespace {

void PushU8(std::vector<uint8_t>& buf, uint8_t v) {
    buf.push_back(v);
}

void PushU16BE(std::vector<uint8_t>& buf, uint16_t v) {
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>(v & 0xFF));
}

void PushU32BE(std::vector<uint8_t>& buf, uint32_t v) {
    buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    buf.push_back(static_cast<uint8_t>(v & 0xFF));
}

void WriteTestFile(const std::filesystem::path& path, const std::vector<uint8_t>& bytes) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        throw std::runtime_error("failed to create '" + path.string() + "'");
    }
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

std::vector<uint8_t> ReadFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        throw std::runtime_error("failed to open '" + path.string() + "'");
    }
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// Builds a synthetic Big-Endian BTI texture (64 bytes total)
std::vector<uint8_t> BuildTestBtiBytes(uint16_t width, uint16_t height) {
    std::vector<uint8_t> buf;
    PushU8(buf, 0x00);          // format = I4 (0x00)
    PushU8(buf, 0x00);          // unknown1
    PushU16BE(buf, width);      // width
    PushU16BE(buf, height);     // height
    PushU8(buf, 0);             // wrapS
    PushU8(buf, 0);             // wrapT
    PushU16BE(buf, 0);          // paletteFormat
    PushU16BE(buf, 0);          // paletteNumEntries
    PushU32BE(buf, 0);          // paletteOffset
    PushU32BE(buf, 0);          // unknown2
    PushU8(buf, 1);             // magFilter
    PushU8(buf, 1);             // minFilter
    PushU16BE(buf, 0);          // unknown3
    PushU8(buf, 1);             // imageCount
    PushU8(buf, 0);             // unknown4
    PushU16BE(buf, 0);          // unknown5
    PushU32BE(buf, 0x20);       // dataOffset = 0x20

    // 32 bytes image data (for 8x8 I4 block)
    for (int i = 0; i < 32; ++i) {
        PushU8(buf, static_cast<uint8_t>(i));
    }
    return buf;
}

// Builds a synthetic Big-Endian RARC archive containing a list of (filename, fileData) items
struct TestItem {
    std::string name;
    std::vector<uint8_t> data;
};

// Builds a synthetic Big-Endian U8 archive
std::vector<uint8_t> BuildTestU8WithItems(const std::vector<TestItem>& items) {
    std::vector<uint8_t> buf;
    uint32_t totalNodes = 1 + static_cast<uint32_t>(items.size());

    std::vector<uint8_t> stringTable;
    stringTable.push_back(0); // Root name is ""

    std::vector<uint32_t> nameOffsets;
    for (const auto& item : items) {
        nameOffsets.push_back(static_cast<uint32_t>(stringTable.size()));
        for (char c : item.name) stringTable.push_back(static_cast<uint8_t>(c));
        stringTable.push_back(0);
    }

    uint32_t rootNodeOffset = 0x20;
    uint32_t nodeTableSize = totalNodes * 12;
    uint32_t stringTableSize = static_cast<uint32_t>(stringTable.size());
    uint32_t headerSize = nodeTableSize + stringTableSize;
    uint32_t dataOffset = (rootNodeOffset + headerSize + 31) & ~31;

    // Header (0x20 bytes)
    PushU32BE(buf, 0x55AA382D); // 'U.8-'
    PushU32BE(buf, rootNodeOffset);
    PushU32BE(buf, headerSize);
    PushU32BE(buf, dataOffset);
    for (int i = 0; i < 16; ++i) PushU8(buf, 0);

    // Root Node (Directory)
    PushU32BE(buf, 0x01000000); // type=1, nameOffset=0
    PushU32BE(buf, 0);          // parentIndex=0
    PushU32BE(buf, totalNodes); // nextIndex=totalNodes

    // File Nodes
    uint32_t curDataOffset = dataOffset;
    for (size_t i = 0; i < items.size(); ++i) {
        curDataOffset = (curDataOffset + 31) & ~31;
        uint32_t flagsAndName = (0x00 << 24) | (nameOffsets[i] & 0x00FFFFFF);
        PushU32BE(buf, flagsAndName);
        PushU32BE(buf, curDataOffset);
        PushU32BE(buf, static_cast<uint32_t>(items[i].data.size()));
        curDataOffset += static_cast<uint32_t>(items[i].data.size());
    }

    // String Table
    for (uint8_t b : stringTable) buf.push_back(b);

    // Pad to dataOffset
    while (buf.size() < dataOffset) buf.push_back(0);

    // File Payloads
    for (const auto& item : items) {
        while (buf.size() % 32 != 0) buf.push_back(0);
        for (uint8_t b : item.data) buf.push_back(b);
    }
    while (buf.size() % 32 != 0) buf.push_back(0);

    return buf;
}

std::vector<uint8_t> BuildTestRarcWithItems(const std::vector<TestItem>& items) {
    std::vector<uint8_t> buf;

    uint32_t numFiles = static_cast<uint32_t>(items.size());

    // Build string table
    std::vector<uint8_t> stringTable;
    std::string rootStr = "ROOT";
    for (char c : rootStr) stringTable.push_back(static_cast<uint8_t>(c));
    stringTable.push_back(0);

    std::vector<uint32_t> nameOffsets;
    for (const auto& item : items) {
        nameOffsets.push_back(static_cast<uint32_t>(stringTable.size()));
        for (char c : item.name) stringTable.push_back(static_cast<uint8_t>(c));
        stringTable.push_back(0);
    }
    // Pad string table to 4 bytes
    while (stringTable.size() % 4 != 0) stringTable.push_back(0);

    // Compute layout
    uint32_t headerLength = 0x20;
    uint32_t dataInfoLength = 0x20;
    uint32_t nodeTableOffset = dataInfoLength;
    uint32_t nodeTableSize = 0x10; // 1 ROOT node
    uint32_t fileEntryOffset = nodeTableOffset + nodeTableSize;
    uint32_t fileEntryTableSize = numFiles * 0x14;
    uint32_t stringTableOffset = fileEntryOffset + fileEntryTableSize;
    uint32_t stringTableLength = static_cast<uint32_t>(stringTable.size());

    uint32_t unalignedDataOffset = stringTableOffset + stringTableLength;
    uint32_t fileDataOffset = (unalignedDataOffset + 31) & ~31;

    // 1. SArcHeader (0x20 bytes)
    PushU32BE(buf, 0x52415243); // 'RARC'
    PushU32BE(buf, 0);          // file_length (placeholder)
    PushU32BE(buf, headerLength);
    PushU32BE(buf, fileDataOffset);
    PushU32BE(buf, 0);          // file_data_length (placeholder)
    PushU32BE(buf, 0);          // mram
    PushU32BE(buf, 0);          // aram
    PushU32BE(buf, 0);          // dvd

    // 2. SArcDataInfo (0x20 bytes)
    PushU32BE(buf, 1);          // num_nodes
    PushU32BE(buf, nodeTableOffset);
    PushU32BE(buf, numFiles);   // num_file_entries
    PushU32BE(buf, fileEntryOffset);
    PushU32BE(buf, stringTableLength);
    PushU32BE(buf, stringTableOffset);
    PushU16BE(buf, numFiles);   // next_free_file_id
    PushU8(buf, 1);             // sync_file_ids
    for (int i = 0; i < 5; ++i) PushU8(buf, 0);

    // 3. Node 0 ('ROOT', 0x10 bytes)
    PushU32BE(buf, 0x524F4F54); // 'ROOT'
    PushU32BE(buf, 0);          // name_offset = 0
    PushU16BE(buf, 0);          // name_hash
    PushU16BE(buf, numFiles);   // num_entries
    PushU32BE(buf, 0);          // first_file_index

    // 4. File Entries (0x14 bytes each)
    uint32_t curDataOffset = 0;
    for (size_t i = 0; i < items.size(); ++i) {
        curDataOffset = (curDataOffset + 31) & ~31;
        PushU16BE(buf, static_cast<uint16_t>(i)); // file_id
        PushU16BE(buf, 0);                        // name_hash
        PushU32BE(buf, (0x01 << 24) | (nameOffsets[i] & 0x00FFFFFF)); // flags + name_offset
        PushU32BE(buf, curDataOffset);            // data_offset
        PushU32BE(buf, static_cast<uint32_t>(items[i].data.size())); // data_size
        PushU32BE(buf, 0);                        // reserved

        curDataOffset += static_cast<uint32_t>(items[i].data.size());
    }

    // 5. String Table
    for (uint8_t b : stringTable) PushU8(buf, b);

    // 6. Pad to fileDataOffset
    while (buf.size() < (headerLength + fileDataOffset)) {
        PushU8(buf, 0);
    }

    // 7. File Payloads (with 32-byte alignment)
    uint32_t writtenData = 0;
    for (const auto& item : items) {
        uint32_t targetOffset = (writtenData + 31) & ~31;
        while (writtenData < targetOffset) {
            PushU8(buf, 0);
            writtenData++;
        }
        for (uint8_t b : item.data) {
            PushU8(buf, b);
            writtenData++;
        }
    }

    uint32_t fileDataLength = (writtenData + 31) & ~31;
    while (writtenData < fileDataLength) {
        PushU8(buf, 0);
        writtenData++;
    }

    // Patch file_length and file_data_length in SArcHeader
    uint32_t totalLen = static_cast<uint32_t>(buf.size());
    buf[4] = static_cast<uint8_t>((totalLen >> 24) & 0xFF);
    buf[5] = static_cast<uint8_t>((totalLen >> 16) & 0xFF);
    buf[6] = static_cast<uint8_t>((totalLen >> 8) & 0xFF);
    buf[7] = static_cast<uint8_t>(totalLen & 0xFF);

    buf[16] = static_cast<uint8_t>((fileDataLength >> 24) & 0xFF);
    buf[17] = static_cast<uint8_t>((fileDataLength >> 16) & 0xFF);
    buf[18] = static_cast<uint8_t>((fileDataLength >> 8) & 0xFF);
    buf[19] = static_cast<uint8_t>(fileDataLength & 0xFF);

    return buf;
}

} // namespace

int main() {
    const auto testFile = std::filesystem::temp_directory_path() / "test_nested_rarc.arc";
    const auto roundtripFile = std::filesystem::temp_directory_path() / "test_nested_rarc_out.arc";

    try {
        // Build 3-level deeply nested archive:
        // Level 3: innermost.bti (width=8, height=8) inside grandchild.arc
        auto bti3 = BuildTestBtiBytes(8, 8);
        auto grandchildArc = BuildTestRarcWithItems({ {"inner_leaf.bti", bti3} });

        // Level 2: grandchild.arc + mid.bti (width=16, height=16) inside child.arc
        auto bti2 = BuildTestBtiBytes(8, 8);
        auto childArc = BuildTestRarcWithItems({ {"grandchild.arc", grandchildArc}, {"mid.bti", bti2} });

        // Level 1 (root): child.arc + root.bti (width=8, height=8) inside root.arc
        auto bti1 = BuildTestBtiBytes(8, 8);
        auto rootArcBytes = BuildTestRarcWithItems({ {"child.arc", childArc}, {"root.bti", bti1} });

        WriteTestFile(testFile, rootArcBytes);

        esfa::interface::Registry registry;
        gcesfa::RegisterDefaultFormats(registry);

        esfa::interface::AssetMeta meta;
        meta.name = "arc";
        meta.offset = 0;
        meta.size = static_cast<uint32_t>(rootArcBytes.size());
        meta.sourceFile = testFile;

        auto fileStream = std::make_shared<esfa::stream::FileStream>(testFile, esfa::stream::FileMode::Read);
        auto bounded = std::make_shared<esfa::stream::BoundedStream>(fileStream, meta.offset, meta.size);
        esfa::binary::Reader reader(bounded);
        reader.SetEndianness(esfa::bit::Endianness::Big);

        std::any ctx = gcesfa::GcContext{ &registry };

        // Parse Root RARC
        auto parsed = registry.Parse("arc", reader, meta, ctx);
        auto rarc = std::static_pointer_cast<gcesfa::formats::RarcArchive>(parsed);

        assert(rarc->signature == 0x52415243);
        assert(rarc->fileEntries.size() == 2);

        // Verify root.bti was swapped in memory
        const auto& rootBtiEntry = rarc->fileEntries[1];
        assert(rootBtiEntry.name == "root.bti");
        uint16_t rootWidthLE = 0, rootHeightLE = 0;
        std::memcpy(&rootWidthLE, rootBtiEntry.data.data() + 2, 2);
        std::memcpy(&rootHeightLE, rootBtiEntry.data.data() + 4, 2);
        assert(rootWidthLE == 8);
        assert(rootHeightLE == 8);

        // Verify child.arc was swapped and contains swapped grandchild.arc + mid.bti
        const auto& childArcEntry = rarc->fileEntries[0];
        assert(childArcEntry.name == "child.arc");

        // Parse child.arc from its swapped memory buffer
        auto childStream = std::make_shared<esfa::stream::MemoryStream>(childArcEntry.data);
        esfa::binary::Reader childReader(childStream);
        childReader.SetEndianness(esfa::bit::Endianness::Big);
        esfa::interface::AssetMeta childMeta{"arc", 0, static_cast<uint32_t>(childArcEntry.data.size()), "child.arc"};
        auto childParsed = registry.Parse("arc", childReader, childMeta, ctx);
        auto childRarc = std::static_pointer_cast<gcesfa::formats::RarcArchive>(childParsed);

        assert(childRarc->fileEntries.size() == 2);
        const auto& midBtiEntry = childRarc->fileEntries[1];
        assert(midBtiEntry.name == "mid.bti");
        uint16_t midWidthLE = 0;
        std::memcpy(&midWidthLE, midBtiEntry.data.data() + 2, 2);
        assert(midWidthLE == 8);

        // Parse grandchild.arc from child.arc (level 3)
        const auto& grandchildEntry = childRarc->fileEntries[0];
        assert(grandchildEntry.name == "grandchild.arc");
        auto grandchildStream = std::make_shared<esfa::stream::MemoryStream>(grandchildEntry.data);
        esfa::binary::Reader grandchildReader(grandchildStream);
        grandchildReader.SetEndianness(esfa::bit::Endianness::Big);
        esfa::interface::AssetMeta gcMeta{"arc", 0, static_cast<uint32_t>(grandchildEntry.data.size()), "grandchild.arc"};
        auto gcParsed = registry.Parse("arc", grandchildReader, gcMeta, ctx);
        auto gcRarc = std::static_pointer_cast<gcesfa::formats::RarcArchive>(gcParsed);

        assert(gcRarc->fileEntries.size() == 1);
        const auto& leafBti = gcRarc->fileEntries[0];
        assert(leafBti.name == "inner_leaf.bti");
        uint16_t leafWidthLE = 0;
        std::memcpy(&leafWidthLE, leafBti.data.data() + 2, 2);
        assert(leafWidthLE == 8);

        // Export entire hierarchy
        auto outFileStream = std::make_shared<esfa::stream::FileStream>(roundtripFile, esfa::stream::FileMode::Write);
        auto outBounded = std::make_shared<esfa::stream::BoundedStream>(outFileStream, 0, 1024 * 1024);
        esfa::binary::Writer writer(outBounded);
        writer.SetEndianness(esfa::bit::Endianness::Native);

        registry.Export("arc", writer, rarc, ctx);
        writer.Close();

        auto leFile = ReadFile(roundtripFile);
        assert(leFile.size() >= 4);
        uint32_t sig = 0;
        std::memcpy(&sig, leFile.data(), 4);
        assert(sig == 0x52415243);

        std::filesystem::remove(testFile);
        std::filesystem::remove(roundtripFile);

        // Test Yaz0-compressed RARC
        std::vector<TestItem> yaz0Items;
        yaz0Items.push_back({"texture.bti", BuildTestBtiBytes(8, 8)});
        auto uncompRarcBytes = BuildTestRarcWithItems(yaz0Items);

        // Trivial Yaz0 compression (literal blocks)
        std::vector<uint8_t> yaz0Bytes;
        yaz0Bytes.push_back('Y'); yaz0Bytes.push_back('a'); yaz0Bytes.push_back('z'); yaz0Bytes.push_back('0');
        uint32_t decSz = static_cast<uint32_t>(uncompRarcBytes.size());
        yaz0Bytes.push_back(static_cast<uint8_t>((decSz >> 24) & 0xFF));
        yaz0Bytes.push_back(static_cast<uint8_t>((decSz >> 16) & 0xFF));
        yaz0Bytes.push_back(static_cast<uint8_t>((decSz >> 8) & 0xFF));
        yaz0Bytes.push_back(static_cast<uint8_t>(decSz & 0xFF));
        for (int i = 0; i < 8; ++i) yaz0Bytes.push_back(0);

        size_t pos = 0;
        while (pos < uncompRarcBytes.size()) {
            yaz0Bytes.push_back(0xFF);
            for (size_t i = 0; i < 8; ++i) {
                if (pos < uncompRarcBytes.size()) {
                    yaz0Bytes.push_back(uncompRarcBytes[pos++]);
                } else {
                    yaz0Bytes.push_back(0);
                }
            }
        }

        WriteTestFile(testFile, yaz0Bytes);

        auto yaz0FileStream = std::make_shared<esfa::stream::FileStream>(testFile, esfa::stream::FileMode::Read);
        auto yaz0Bounded = std::make_shared<esfa::stream::BoundedStream>(yaz0FileStream, 0, yaz0Bytes.size());
        esfa::binary::Reader yaz0Reader(yaz0Bounded);
        yaz0Reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta yaz0Meta{"arc", 0, static_cast<uint32_t>(yaz0Bytes.size()), testFile};
        auto yaz0Parsed = registry.Parse("arc", yaz0Reader, yaz0Meta, ctx);
        auto yaz0Rarc = std::static_pointer_cast<gcesfa::formats::RarcArchive>(yaz0Parsed);
        assert(yaz0Rarc != nullptr);
        assert(yaz0Rarc->fileEntries.size() == 1);
        assert(yaz0Rarc->fileEntries[0].name == "texture.bti");

        // Test U8 Archive
        std::vector<TestItem> u8Items;
        u8Items.push_back({"texture.bti", BuildTestBtiBytes(8, 8)});
        auto u8Bytes = BuildTestU8WithItems(u8Items);

        WriteTestFile(testFile, u8Bytes);

        auto u8FileStream = std::make_shared<esfa::stream::FileStream>(testFile, esfa::stream::FileMode::Read);
        auto u8Bounded = std::make_shared<esfa::stream::BoundedStream>(u8FileStream, 0, u8Bytes.size());
        esfa::binary::Reader u8Reader(u8Bounded);
        u8Reader.SetEndianness(esfa::bit::Endianness::Big);

        esfa::interface::AssetMeta u8Meta{"arc", 0, static_cast<uint32_t>(u8Bytes.size()), testFile};
        auto u8Parsed = registry.Parse("arc", u8Reader, u8Meta, ctx);
        auto u8Rarc = std::static_pointer_cast<gcesfa::formats::RarcArchive>(u8Parsed);
        assert(u8Rarc != nullptr);
        assert(u8Rarc->isU8);
        assert(u8Rarc->u8Nodes.size() == 2);
        assert(u8Rarc->u8Nodes[1].name == "texture.bti");

        // Export U8 roundtrip
        auto u8OutStream = std::make_shared<esfa::stream::FileStream>(roundtripFile, esfa::stream::FileMode::Write);
        esfa::binary::Writer u8Writer(u8OutStream);
        u8Writer.SetEndianness(esfa::bit::Endianness::Native);
        registry.Export("arc", u8Writer, u8Rarc, ctx);
        u8Writer.Close();

        auto u8Exported = ReadFile(roundtripFile);
        assert(u8Exported.size() >= 4);
        uint32_t u8Magic = 0;
        std::memcpy(&u8Magic, u8Exported.data(), 4);
        assert(u8Magic == 0x55AA382D);

        std::filesystem::remove(testFile);
        std::filesystem::remove(roundtripFile);

        std::cout << "test_rarc: 3-level infinite nested archive, Yaz0, and U8 archive tests passed successfully!\n";
        return 0;
    } catch (const std::exception& e) {
        std::filesystem::remove(testFile);
        std::filesystem::remove(roundtripFile);
        std::cerr << "test_rarc failed: " << e.what() << "\n";
        return 1;
    }
}
