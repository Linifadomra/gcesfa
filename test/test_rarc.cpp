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
#include "esfa/processing/stream/memory_view_stream.hpp"
#include "gcesfa/formats/archives/rarc.hpp"
#include "gcesfa/formats/j2d/bti.hpp"
#include "gcesfa/context.hpp"
#include "gcesfa/gcesfa.hpp"
#include "gcesfa/search/search.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;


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
    uint8_t flags = 0x01;
};

void Require(bool cond, const char* msg) {
    if (!cond) {
        throw std::runtime_error(msg);
    }
}

uint16_t ReadLE16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

uint32_t ReadLE32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

std::vector<uint8_t> CompressYaz0Literal(const std::vector<uint8_t>& src) {
    std::vector<uint8_t> out;
    PushTagBE(out, "Yaz0");
    PushU32BE(out, static_cast<uint32_t>(src.size()));
    for (int i = 0; i < 8; ++i) {
        PushU8(out, 0);
    }
    size_t pos = 0;
    while (pos < src.size()) {
        PushU8(out, 0xFF);
        for (size_t i = 0; i < 8; ++i) {
            PushU8(out, pos < src.size() ? src[pos++] : 0);
        }
    }
    return out;
}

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
    uint32_t dataOffset = (rootNodeOffset + headerSize + 31u) & ~31u;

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
        curDataOffset = (curDataOffset + 31u) & ~31u;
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
    uint32_t fileDataOffset = (unalignedDataOffset + 31u) & ~31u;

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
    PushU16BE(buf, static_cast<uint16_t>(numFiles)); // next_free_file_id
    PushU8(buf, 1);             // sync_file_ids
    for (int i = 0; i < 5; ++i) PushU8(buf, 0);

    // 3. Node 0 ('ROOT', 0x10 bytes)
    PushU32BE(buf, 0x524F4F54); // 'ROOT'
    PushU32BE(buf, 0);          // name_offset = 0
    PushU16BE(buf, 0);          // name_hash
    PushU16BE(buf, static_cast<uint16_t>(numFiles)); // num_entries
    PushU32BE(buf, 0);          // first_file_index

    // 4. File Entries (0x14 bytes each)
    uint32_t curDataOffset = 0;
    for (size_t i = 0; i < items.size(); ++i) {
        curDataOffset = (curDataOffset + 31u) & ~31u;
        PushU16BE(buf, static_cast<uint16_t>(i)); // file_id
        PushU16BE(buf, 0);                        // name_hash
        PushU32BE(buf, (static_cast<uint32_t>(items[i].flags) << 24) | (nameOffsets[i] & 0x00FFFFFFu)); // flags + name_offset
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
        uint32_t targetOffset = (writtenData + 31u) & ~31u;
        while (writtenData < targetOffset) {
            PushU8(buf, 0);
            writtenData++;
        }
        for (uint8_t b : item.data) {
            PushU8(buf, b);
            writtenData++;
        }
    }

    uint32_t fileDataLength = (writtenData + 31u) & ~31u;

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
    const auto passthroughDir = std::filesystem::temp_directory_path() / "gcesfa_test_rarc_passthrough";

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
        std::any ctx = gcesfa::GcContext{ &registry };

        {
            esfa::interface::AssetMeta meta;
            meta.name = "arc";
            meta.offset = 0;
            meta.size = static_cast<uint32_t>(rootArcBytes.size());
            meta.sourceFile = testFile;

            auto fileStream = std::make_shared<esfa::stream::FileStream>(testFile, esfa::stream::FileMode::Read);
            auto bounded = std::make_shared<esfa::stream::BoundedStream>(fileStream, meta.offset, meta.size);
            esfa::binary::Reader reader(bounded);
            reader.SetEndianness(esfa::bit::Endianness::Big);

            // Parse Root RARC
            auto parsed = registry.Parse("arc", reader, meta, ctx);
            auto rarc = std::static_pointer_cast<gcesfa::formats::RarcArchive>(parsed);

            assert(rarc->signature == 0x52415243);
            assert(rarc->fileEntries.size() == 2);

            // Verify root.bti was exported in memory
            const auto& rootBtiEntry = rarc->fileEntries[1];
            assert(rootBtiEntry.name == "root.bti");
            assert((rootBtiEntry.data[2] | (rootBtiEntry.data[3] << 8)) == 8);
            assert((rootBtiEntry.data[4] | (rootBtiEntry.data[5] << 8)) == 8);

            // Verify child.arc was swapped and contains swapped grandchild.arc + mid.bti
            const auto& childArcEntry = rarc->fileEntries[0];
            assert(childArcEntry.name == "child.arc");

            // Parse child.arc from its swapped memory buffer
            auto childStream = std::make_shared<esfa::stream::MemoryViewStream>(childArcEntry.data);
            esfa::binary::Reader childReader(childStream);
            childReader.SetEndianness(esfa::bit::Endianness::Big);
            esfa::interface::AssetMeta childMeta{"arc", 0, static_cast<uint32_t>(childArcEntry.data.size()), "child.arc"};
            auto childParsed = registry.Parse("arc", childReader, childMeta, ctx);
            auto childRarc = std::static_pointer_cast<gcesfa::formats::RarcArchive>(childParsed);

            assert(childRarc->fileEntries.size() == 2);
            const auto& midBtiEntry = childRarc->fileEntries[1];
            assert(midBtiEntry.name == "mid.bti");
            assert((midBtiEntry.data[2] | (midBtiEntry.data[3] << 8)) == 8);

            // Parse grandchild.arc from child.arc (level 3)
            const auto& grandchildEntry = childRarc->fileEntries[0];
            assert(grandchildEntry.name == "grandchild.arc");
            auto grandchildStream = std::make_shared<esfa::stream::MemoryViewStream>(grandchildEntry.data);
            esfa::binary::Reader grandchildReader(grandchildStream);
            grandchildReader.SetEndianness(esfa::bit::Endianness::Big);
            esfa::interface::AssetMeta gcMeta{"arc", 0, static_cast<uint32_t>(grandchildEntry.data.size()), "grandchild.arc"};
            auto gcParsed = registry.Parse("arc", grandchildReader, gcMeta, ctx);
            auto gcRarc = std::static_pointer_cast<gcesfa::formats::RarcArchive>(gcParsed);

            assert(gcRarc->fileEntries.size() == 1);
            const auto& leafBti = gcRarc->fileEntries[0];
            assert(leafBti.name == "inner_leaf.bti");
            assert((leafBti.data[2] | (leafBti.data[3] << 8)) == 8);

            // Export entire hierarchy
            auto outFileStream = std::make_shared<esfa::stream::FileStream>(roundtripFile, esfa::stream::FileMode::Write);
            auto outBounded = std::make_shared<esfa::stream::BoundedStream>(outFileStream, 0, 1024 * 1024);
            esfa::binary::Writer writer(outBounded);
            writer.SetEndianness(esfa::bit::Endianness::Native);

            registry.Export("arc", writer, rarc, ctx);
            writer.Close();
        }

        auto leFile = ReadFile(roundtripFile);
        assert(leFile.size() >= 4);
        assert((leFile[0] == 'R' && leFile[1] == 'A' && leFile[2] == 'R' && leFile[3] == 'C') ||
               (leFile[0] == 'C' && leFile[1] == 'R' && leFile[2] == 'A' && leFile[3] == 'R'));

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

        {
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
        }

        // Test U8 Archive
        std::vector<TestItem> u8Items;
        u8Items.push_back({"texture.bti", BuildTestBtiBytes(8, 8)});
        auto u8Bytes = BuildTestU8WithItems(u8Items);

        WriteTestFile(testFile, u8Bytes);

        {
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
        }

        auto u8Exported = ReadFile(roundtripFile);
        assert(u8Exported.size() >= 4);
        assert((u8Exported[0] == 0x55 && u8Exported[1] == 0xAA && u8Exported[2] == 0x38 && u8Exported[3] == 0x2D) ||
               (u8Exported[0] == 0x2D && u8Exported[1] == 0x38 && u8Exported[2] == 0xAA && u8Exported[3] == 0x55));

        std::filesystem::remove(testFile);
        std::filesystem::remove(roundtripFile);

        // ARAM/MRAM/DVD preload sizing and inner *.bti.szs swap
        {
            auto aramBti = BuildTestBtiBytes(8, 8);
            auto aramBtiSzs = CompressYaz0Literal(aramBti);
            auto mramBti = BuildTestBtiBytes(8, 8);
            std::vector<uint8_t> dvdData(72, 0xAB);

            auto mixedRarc = BuildTestRarcWithItems({
                {"icon.bti.szs", aramBtiSzs, 0xA5},
                {"ui.bti", mramBti, 0x11},
                {"extra_aram.bin", std::vector<uint8_t>(48, 0x12), 0x21},
                {"movie.bin", dvdData, 0x41},
            });
            auto swapped = gcesfa::InMemorySwapAlloc(registry, "arc", mixedRarc.data(), mixedRarc.size());
            Require(swapped.size() >= 0x40, "mixed RARC export too small");
            const uint32_t hdrLen = ReadLE32(swapped.data() + 0x08);
            const uint32_t dataOfs = ReadLE32(swapped.data() + 0x0C);
            const uint32_t dataLen = ReadLE32(swapped.data() + 0x10);
            const uint32_t mramSz = ReadLE32(swapped.data() + 0x14);
            const uint32_t aramSz = ReadLE32(swapped.data() + 0x18);
            const uint32_t dvdSz = ReadLE32(swapped.data() + 0x1C);
            Require(mramSz == 64u, "mramSize mismatch");
            Require(aramSz == 128u, "aramSize mismatch");
            Require(dvdSz == 96u, "dvdSize mismatch");
            Require(dataLen == mramSz + aramSz + dvdSz, "fileDataLength mismatch");

            const uint32_t feOfs = ReadLE32(swapped.data() + hdrLen + 0x0C);
            const size_t feBase = static_cast<size_t>(hdrLen) + feOfs;
            const size_t dataBase = static_cast<size_t>(hdrLen) + dataOfs;
            const uint8_t iconFlags = static_cast<uint8_t>(ReadLE32(swapped.data() + feBase + 0x04) >> 24);
            const uint32_t iconOfs = ReadLE32(swapped.data() + feBase + 0x08);
            const uint32_t uiOfs = ReadLE32(swapped.data() + feBase + 0x14 + 0x08);
            const uint32_t movieOfs = ReadLE32(swapped.data() + feBase + 3 * 0x14 + 0x08);
            Require(iconFlags == 0x21u, "icon.bti.szs flags not updated");
            Require(uiOfs == 0u, "MRAM entry not placed first");
            Require(iconOfs == mramSz, "ARAM entry not placed after MRAM");
            Require(movieOfs == mramSz + aramSz, "DVD entry not placed after ARAM");

            const uint8_t* iconBti = swapped.data() + dataBase + iconOfs;
            Require(ReadLE16(iconBti + 0x02) == 8u && ReadLE16(iconBti + 0x04) == 8u, "icon.bti.szs header not swapped");
            Require(ReadLE32(iconBti + 0x1C) == 0x20u, "icon.bti.szs dataOffset not swapped");
        }

        // U8 inner *.bti.szs swap
        {
            auto u8BtiSzs = CompressYaz0Literal(BuildTestBtiBytes(8, 8));
            auto u8WithSzs = BuildTestU8WithItems({{"logo.bti.szs", u8BtiSzs}});
            auto swapped = gcesfa::InMemorySwapAlloc(registry, "arc", u8WithSzs.data(), u8WithSzs.size());
            const uint32_t rootOfs = ReadLE32(swapped.data() + 0x04);
            const uint32_t fileOfs = ReadLE32(swapped.data() + rootOfs + 12 + 4);
            const uint32_t fileSz = ReadLE32(swapped.data() + rootOfs + 12 + 8);
            Require(fileOfs + fileSz <= swapped.size() && fileSz >= 0x20, "U8 inner bti.szs out of bounds");
            const uint8_t* bti = swapped.data() + fileOfs;
            Require(ReadLE16(bti + 0x02) == 8u && ReadLE32(bti + 0x1C) == 0x20u, "U8 logo.bti.szs not swapped");
        }

        // Non-RARC Yaz0 .szs passthrough, short/0-byte passthrough, untagged fallback, and SwapAssets dispatch
        {
            Require(gcesfa::kSwapSchemaVersion >= 21, "unexpected kSwapSchemaVersion");

            // 0-byte, <4-byte, short non-RARC, and truncated <0x20 RARC passthrough
            auto zeroOut = gcesfa::InMemorySwapAlloc(registry, "arc", nullptr, 0);
            Require(zeroOut.empty(), "0-byte arc must export 0 bytes");

            const std::vector<uint8_t> short3 = {1, 2, 3};
            Require(gcesfa::InMemorySwapAlloc(registry, "arc", short3.data(), short3.size()) == short3,
                    "3-byte passthrough altered bytes");

            const std::vector<uint8_t> shortNonRarc = {'N', 'O', 'P', 'E', 1, 2, 3, 4, 5, 6, 7, 8};
            Require(gcesfa::InMemorySwapAlloc(registry, "arc", shortNonRarc.data(), shortNonRarc.size()) == shortNonRarc,
                    "short non-RARC passthrough altered bytes");

            const std::vector<uint8_t> truncRarc = {'R', 'A', 'R', 'C', 0, 0, 0, 16, 0, 0, 0, 32, 0, 0, 0, 0};
            Require(gcesfa::InMemorySwapAlloc(registry, "arc", truncRarc.data(), truncRarc.size()) == truncRarc,
                    "truncated <0x20 RARC passthrough altered bytes");

            const std::vector<uint8_t> truncU8 = {0x55, 0xAA, 0x38, 0x2D, 0, 0, 0, 32, 0, 0, 0, 12, 0, 0, 0, 64};
            Require(gcesfa::InMemorySwapAlloc(registry, "arc", truncU8.data(), truncU8.size()) == truncU8,
                    "truncated <0x20 U8 passthrough altered bytes");

            const auto truncRarcSzs = CompressYaz0Literal(truncRarc);
            Require(gcesfa::InMemorySwapAlloc(registry, "szs", truncRarcSzs.data(), truncRarcSzs.size()) == truncRarcSzs,
                    "Yaz0 truncated <0x20 RARC passthrough altered compressed bytes");

            // Untagged (0x01) archive with non-zero original aramSize updates aramSize to fileDataLength
            {
                auto untaggedBe = BuildTestRarcWithItems({{"raw.bin", std::vector<uint8_t>(48, 0x55), 0x01}});
                untaggedBe[24] = 0; untaggedBe[25] = 0; untaggedBe[26] = 0; untaggedBe[27] = 32; // stale aramSize=32
                auto untaggedOut = gcesfa::InMemorySwapAlloc(registry, "arc", untaggedBe.data(), untaggedBe.size());
                Require(ReadLE32(untaggedOut.data() + 0x18) == 64u, "untagged aramSize fallback mismatch");
            }

            // Rejected known extension must not fall through to magic sniffing; nested U8 inside RARC swaps
            {
                std::vector<uint8_t> tplMagic = {
                    0x00, 0x20, 0xAF, 0x30, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0C,
                    0x00, 0x00, 0x00, 0x14, 0x00, 0x00, 0x00, 0x00
                };
                tplMagic.resize(0x60, 0);
                tplMagic[0x15] = 8; tplMagic[0x17] = 8; tplMagic[0x1F] = 0x40;
                auto nestedU8 = BuildTestU8WithItems({{"inner.bti.szs", CompressYaz0Literal(BuildTestBtiBytes(8, 8))}});
                auto edgeRarc = BuildTestRarcWithItems({
                    {"fake.arc", tplMagic, 0x11},
                    {"fake.arc.szs", CompressYaz0Literal(tplMagic), 0xA5},
                    {"tiny.bti.szs", CompressYaz0Literal(std::vector<uint8_t>(12, 0x77)), 0xA5},
                    {"sub_u8.arc", nestedU8, 0x11},
                });
                auto edgeOut = gcesfa::InMemorySwapAlloc(registry, "arc", edgeRarc.data(), edgeRarc.size());
                const uint32_t hdrLen = ReadLE32(edgeOut.data() + 0x08);
                const uint32_t dataOfs = ReadLE32(edgeOut.data() + 0x0C);
                const uint32_t feOfs = ReadLE32(edgeOut.data() + hdrLen + 0x0C);
                const size_t feBase = static_cast<size_t>(hdrLen) + feOfs;
                const size_t dataBase = static_cast<size_t>(hdrLen) + dataOfs;

                const uint32_t fakeArcOfs = ReadLE32(edgeOut.data() + feBase + 0x08);
                Require(std::memcmp(edgeOut.data() + dataBase + fakeArcOfs, tplMagic.data(), 4) == 0,
                        "fake.arc with TPL magic was wrongly swapped");

                const uint32_t fakeArcSzsOfs = ReadLE32(edgeOut.data() + feBase + 0x14 + 0x08);
                Require(std::memcmp(edgeOut.data() + dataBase + fakeArcSzsOfs, tplMagic.data(), 4) == 0,
                        "fake.arc.szs with TPL magic was wrongly swapped");

                const uint32_t tinyOfs = ReadLE32(edgeOut.data() + feBase + 2 * 0x14 + 0x08);
                const uint32_t tinySz = ReadLE32(edgeOut.data() + feBase + 2 * 0x14 + 0x0C);
                Require(tinySz == 12u && edgeOut[dataBase + tinyOfs] == 0x77,
                        "tiny.bti.szs payload mismatch");

                const uint32_t subU8Ofs = ReadLE32(edgeOut.data() + feBase + 3 * 0x14 + 0x08);
                const uint8_t* u8Ptr = edgeOut.data() + dataBase + subU8Ofs;
                Require(ReadLE32(u8Ptr) == 0x55AA382Du, "nested U8 inside RARC was not swapped");
                const uint32_t u8RootOfs = ReadLE32(u8Ptr + 0x04);
                const uint32_t u8InnerOfs = ReadLE32(u8Ptr + u8RootOfs + 12 + 4);
                Require(ReadLE32(u8Ptr + u8InnerOfs + 0x1C) == 0x20u, "inner.bti.szs inside nested U8 not swapped");
            }

            // SwapAssets Yaz0 dispatch
            std::vector<uint8_t> rawRel(64, 0x22);
            rawRel[0] = 0x00; rawRel[1] = 0x00; rawRel[2] = 0x00; rawRel[3] = 0x01;
            auto relSzs = CompressYaz0Literal(rawRel);
            auto directOut = gcesfa::InMemorySwapAlloc(registry, "szs", relSzs.data(), relSzs.size());
            Require(directOut == relSzs, "direct non-RARC .szs passthrough altered bytes");

            // TryInMemorySwap parity for Yaz0 archive/non-archive payloads
            {
                auto tryRelBuf = relSzs;
                Require(gcesfa::TryInMemorySwap(registry, "module.rel.szs", tryRelBuf),
                        "TryInMemorySwap should match .szs");
                Require(tryRelBuf == relSzs, "TryInMemorySwap altered non-RARC .szs bytes");

                auto tryRarcBuf = CompressYaz0Literal(BuildTestRarcWithItems({{"tex.bti", BuildTestBtiBytes(8, 8), 0x11}}));
                Require(gcesfa::TryInMemorySwap(registry, "valid.szs", tryRarcBuf),
                        "TryInMemorySwap should match valid RARC .szs");
                Require(tryRarcBuf.size() >= 0x40 && ReadLE32(tryRarcBuf.data()) == 0x52415243u,
                        "TryInMemorySwap failed to swap valid Yaz0 RARC .szs");

                auto tryBtiBuf = CompressYaz0Literal(BuildTestBtiBytes(8, 8));
                Require(gcesfa::TryInMemorySwap(registry, "compressed.bti", tryBtiBuf),
                        "TryInMemorySwap should match .bti");
                Require(tryBtiBuf.size() == 64 && ReadLE16(tryBtiBuf.data() + 0x02) == 8u && ReadLE32(tryBtiBuf.data() + 0x1C) == 0x20u,
                        "TryInMemorySwap failed to Yaz0-decompress and swap .bti");
            }

            std::filesystem::remove_all(passthroughDir);
            std::filesystem::create_directories(passthroughDir);
            const auto relPath = passthroughDir / "module.rel.szs";
            const auto nonRarcArcPath = passthroughDir / "non_rarc.arc";
            const auto nonRarcRarcPath = passthroughDir / "non_rarc.rarc";
            const auto validRarcSzsPath = passthroughDir / "valid_rarc.szs";
            const auto validU8SzsPath = passthroughDir / "valid_u8.szs";
            const auto yaz0BtiPath = passthroughDir / "compressed.bti";

            WriteTestFile(relPath, relSzs);
            WriteTestFile(nonRarcArcPath, relSzs);
            WriteTestFile(nonRarcRarcPath, relSzs);
            WriteTestFile(validRarcSzsPath, CompressYaz0Literal(BuildTestRarcWithItems({{"tex.bti", BuildTestBtiBytes(8, 8), 0x11}})));
            WriteTestFile(validU8SzsPath, CompressYaz0Literal(BuildTestU8WithItems({{"tex.bti", BuildTestBtiBytes(8, 8)}})));
            WriteTestFile(yaz0BtiPath, CompressYaz0Literal(BuildTestBtiBytes(8, 8)));

            gcesfa::search::SearchConfig cfg;
            auto catalog = gcesfa::BuildAssetCatalog(registry, passthroughDir, cfg);
            Require(catalog.size() == 6, "worker dispatch catalog size mismatch");
            gcesfa::SwapAssets(registry, passthroughDir, catalog, {}, 2);

            Require(ReadFile(relPath) == relSzs, "SwapAssets altered non-RARC .szs bytes");
            Require(ReadFile(nonRarcArcPath) == relSzs, "SwapAssets altered non-RARC .arc bytes");
            Require(ReadFile(nonRarcRarcPath) == relSzs, "SwapAssets altered non-RARC .rarc bytes");
            const auto validRarcOut = ReadFile(validRarcSzsPath);
            Require(validRarcOut.size() >= 0x40 && ReadLE32(validRarcOut.data()) == 0x52415243u,
                    "SwapAssets failed to decompress/swap valid RARC .szs");
            const auto validU8Out = ReadFile(validU8SzsPath);
            Require(validU8Out.size() >= 0x40 && ReadLE32(validU8Out.data()) == 0x55AA382Du,
                    "SwapAssets failed to decompress/swap valid U8 .szs");
            const auto swappedBtiOut = ReadFile(yaz0BtiPath);
            Require(swappedBtiOut.size() == 64 && ReadLE16(swappedBtiOut.data() + 0x02) == 8u && ReadLE32(swappedBtiOut.data() + 0x1C) == 0x20u,
                    "SwapAssets failed to Yaz0-decompress and swap non-archive .bti");

            // SearchConfig::exclude skips matching files, prunes directories, and overrides match
            std::filesystem::remove(passthroughDir / ".gcesfa");
            std::filesystem::create_directories(passthroughDir / "skip_dir");
            WriteTestFile(passthroughDir / "skip_dir" / "nested.bti", BuildTestBtiBytes(8, 8));
            bool visitedPrunedChild = false;
            cfg.match = [](std::string_view p) -> gcesfa::search::matchResult {
                if (p.size() >= 4 && p.compare(p.size() - 4, 4, ".szs") == 0) {
                    return {true, "szs"};
                }
                return {false, ""};
            };
            cfg.exclude = [&visitedPrunedChild](std::string_view p) {
                const auto sep = p.find_last_of("/\\");
                const std::string_view base = (sep == std::string_view::npos) ? p : p.substr(sep + 1);
                if (base == "nested.bti") {
                    visitedPrunedChild = true;
                }
                const bool isSzs = base.size() >= 4 && base.compare(base.size() - 4, 4, ".szs") == 0;
                return isSzs || base == "skip_dir";
            };
            auto excludedCatalog = gcesfa::BuildAssetCatalog(registry, passthroughDir, cfg);
            Require(!visitedPrunedChild, "SearchConfig::exclude did not prune excluded directory");
            Require(excludedCatalog.size() == 3, "SearchConfig::exclude did not skip .szs files and skip_dir");
            std::filesystem::remove_all(passthroughDir);
        }

        std::cout << "test_rarc: passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::error_code ec;
        std::filesystem::remove(testFile, ec);
        std::filesystem::remove(roundtripFile, ec);
        std::filesystem::remove_all(passthroughDir, ec);
        std::cerr << "test_rarc failed: " << e.what() << "\n";
        return 1;
    }
}
