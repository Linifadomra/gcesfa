/**
 * @file rlyt.cpp
 *
 * Parser and exporter for Nintendo NW4R RLYT layout format.
 *
 * References:
 *  - nw4r::lyt::res namespace in NW4R headers
 */

#include "gcesfa/formats/nw4r/rlyt.hpp"
#include "gcesfa/utils/writer_utils.hpp"
#include "gcesfa/logger.hpp"

#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/stream.hpp"

namespace {

using gcesfa::utils::ReadBE32;
using gcesfa::utils::ReadBE16;

static void SwapU32(uint8_t* data, size_t offset) {
    uint32_t value = ReadBE32(data + offset);
    std::memcpy(data + offset, &value, sizeof(value));
}

static void SwapU16(uint8_t* data, size_t offset) {
    uint16_t value = ReadBE16(data + offset);
    std::memcpy(data + offset, &value, sizeof(value));
}

static void SwapF32(uint8_t* data, size_t offset) {
    uint32_t temp = ReadBE32(data + offset);
    std::memcpy(data + offset, &temp, sizeof(temp));
}

static void SwapRlytBlockData(uint32_t blockKind, uint8_t* data, size_t size, gcesfa::formats::RlytFile* rlyt) {
    if (size < 8) return;

    const uint32_t lyt1 = 0x6C797431;  // 'lyt1'
    const uint32_t pan1 = 0x70616E31;  // 'pan1'
    const uint32_t pic1 = 0x70696331;  // 'pic1'
    const uint32_t txt1 = 0x74787431;  // 'txt1'
    const uint32_t wnd1 = 0x776E6431;  // 'wnd1'
    const uint32_t bnd1 = 0x626E6431;  // 'bnd1'
    const uint32_t mat1 = 0x6D617431;  // 'mat1'
    const uint32_t txl1 = 0x74786C31;  // 'txl1'
    const uint32_t fnl1 = 0x666E6C31;  // 'fnl1'
    const uint32_t grp1 = 0x67727031;  // 'grp1'
    const uint32_t grs1 = 0x67727331;  // 'grs1'
    const uint32_t gre1 = 0x67726531;  // 'gre1'
    const uint32_t pas1 = 0x70617331;  // 'pas1'
    const uint32_t pae1 = 0x70616531;  // 'pae1'
    const uint32_t usd1 = 0x75736431;  // 'usd1'

    // lyt1: originType (u8), padding (3), layoutSize (f32, f32)
    if (blockKind == lyt1 && size >= 12) {
        SwapF32(data, 4);  // width
        SwapF32(data, 8);  // height
    }
    // pan1/pic1/txt1/wnd1/bnd1: Pane base structure (68 bytes of data after 8-byte header)
    else if ((blockKind == pan1 || blockKind == pic1 || blockKind == txt1 ||
              blockKind == wnd1 || blockKind == bnd1) && size >= 68) {
        // Pane data: flag (u8), basePosition (u8), alpha (u8), padding (u8), name[16], userData[8]
        // translate (f32*3), rotate (f32*3), scale (f32*2), size (f32*2)
        // Floats start at offset 28 and end at offset 67 (total Pane data is 68 bytes)
        for (size_t i = 28; i < 68 && i + 4 <= size; i += 4) {
            SwapF32(data, i);  // All floats in pane
        }

        // pic1: Picture extends Pane, so Pane data is 68 bytes
        if (blockKind == pic1 && size >= 68) {
            // Swap vtxCols[4]
            for (size_t i = 68; i < 84 && i + 4 <= size; i += 4) {
                SwapU32(data, i);  // vtxCols
            }
            // Swap materialIdx
            if (size >= 86) {
                SwapU16(data, 84);  // materialIdx
            }
        }
        // txt1: TextBox extends Pane, so Pane data is 68 bytes
        else if (blockKind == txt1 && size >= 68) {
            if (size >= 70) SwapU16(data, 68);   // textBufBytes
            if (size >= 72) SwapU16(data, 70);   // textStrBytes
            if (size >= 74) SwapU16(data, 72);   // materialIdx
            if (size >= 76) SwapU16(data, 74);   // fontIdx
            if (size >= 84) SwapU32(data, 80);   // textStrOffset
            if (size >= 88) SwapU32(data, 84);   // textCols[0]
            if (size >= 92) SwapU32(data, 88);   // textCols[1]
            if (size >= 96) SwapF32(data, 92);   // fontSize.width
            if (size >= 100) SwapF32(data, 96);  // fontSize.height
            if (size >= 104) SwapF32(data, 100); // charSpace
            if (size >= 108) SwapF32(data, 104); // lineSpace
        }
        // wnd1: Window extends Pane, so Pane data is 68 bytes (8 byte header)
        // Then: inflation (f32*4), frameNum (u8), padding[3], contentOffset (u32), frameOffsetTableOffset (u32)
        else if (blockKind == wnd1 && size >= 68) {
            // Log pane name (at offset 4 in Pane data, after stripping DataBlockHeader)
            // Pane: flag(1), basePosition(1), alpha(1), padding(1), name[16]
            char paneName[17] = {0};
            if (size >= 20) {
                std::memcpy(paneName, data + 4, 16);
                paneName[16] = '\0';
            }
            gcesfa::log(gcesfa::LogLevel::Debug, "[GCESFA] wnd1: Processing window '%s', size=%zu", paneName, size);

            if (size >= 72) SwapF32(data, 68);   // inflation.l
            if (size >= 76) SwapF32(data, 72);   // inflation.r
            if (size >= 80) SwapF32(data, 76);   // inflation.t
            if (size >= 84) SwapF32(data, 80);   // inflation.b

            // Read offsets before swapping
            uint32_t contentOffset = (size >= 92) ? ReadBE32(data + 88) : 0;
            uint32_t frameOffsetTableOffset = (size >= 96) ? ReadBE32(data + 92) : 0;
            uint8_t frameNum = (size >= 85) ? data[84] : 0;

            gcesfa::log(gcesfa::LogLevel::Debug, "[GCESFA] wnd1 '%s': Read contentOffset=%u, frameOffsetTableOffset=%u, frameNum=%u", paneName, contentOffset, frameOffsetTableOffset, frameNum);

            if (size >= 92) SwapU32(data, 88);   // contentOffset
            if (size >= 96) SwapU32(data, 92);   // frameOffsetTableOffset

            // Swap WindowContent structure at contentOffset
            // contentOffset is relative to the Window structure, which starts at the block data
            // Window structure is: Pane (68 bytes), then inflation/frameNum/padding/contentOffset/frameOffsetTableOffset
            if (contentOffset > 0 && contentOffset + 20 <= size) {
                uint16_t matIdx = ReadBE16(data + contentOffset + 16);
                uint8_t byte0_before = data[contentOffset + 16];
                uint8_t byte1_before = data[contentOffset + 17];

                SwapU32(data, contentOffset + 0);   // vtxCols[0]
                SwapU32(data, contentOffset + 4);   // vtxCols[1]
                SwapU32(data, contentOffset + 8);   // vtxCols[2]
                SwapU32(data, contentOffset + 12);  // vtxCols[3]
                SwapU16(data, contentOffset + 16);  // materialIdx

                uint8_t byte0_after = data[contentOffset + 16];
                uint8_t byte1_after = data[contentOffset + 17];

                if (strcmp(paneName, "ShaWindow") == 0) {
                    gcesfa::log(gcesfa::LogLevel::Warning, "[GCESFA] ***** FILE='%s' wnd1 'ShaWindow': matIdx=%u, BEFORE: [%02X %02X], AFTER: [%02X %02X]",
                        rlyt->sourceFile.c_str(), matIdx, byte0_before, byte1_before, byte0_after, byte1_after);
                }
                // texCoordNum (u8) and padding (u8) don't need swapping
            }

            // Swap WindowFrame structures
            if (frameNum > 0 && frameOffsetTableOffset > 0 && frameOffsetTableOffset + frameNum * 4 <= size) {
                for (size_t i = 0; i < frameNum; ++i) {
                    uint32_t frameOffset = ReadBE32(data + frameOffsetTableOffset + i * 4);
                    SwapU32(data, frameOffsetTableOffset + i * 4);  // Swap the offset itself

                    // Swap WindowFrame at frameOffset
                    if (frameOffset > 0 && frameOffset + 4 <= size) {
                        SwapU16(data, frameOffset + 0);  // materialIdx
                        // textureFlip (u8) and padding (u8) don't need swapping
                    }
                }
            }
        }
    }
    // mat1: materialNum (u16), padding (u16), then offsets table, then Material structures
    else if (blockKind == mat1 && size >= 4) {
        uint16_t matNum = ReadBE16(data);
        SwapU16(data, 0);  // materialNum

        // First pass: collect all material offsets before swapping them
        std::vector<uint32_t> matOffsets;
        for (size_t i = 0; i < matNum && (4 + i * 4 + 4) <= size; ++i) {
            matOffsets.push_back(ReadBE32(data + 4 + i * 4));
        }

        // Swap the offset table
        for (size_t i = 0; i < matNum && (4 + i * 4) < size; ++i) {
            SwapU32(data, 4 + i * 4);
        }

        // Swap each Material structure
        // Offsets are relative to MaterialList structure start (including the 8-byte DataBlockHeader)
        for (uint32_t matOffset : matOffsets) {
            if (matOffset >= 8 && matOffset >= 4 + matNum * 4 && matOffset - 8 + 64 <= size) {
                uint8_t* matData = data + matOffset - 8;
                // res::Material: name[20], tevCols[3] (GXColorS10), tevKCols[4] (GXColor), resNum (u32)
                // name[20] at offset 0. No swap needed (char array)
                // tevCols[3] at offset 20: each GXColorS10 is 8 bytes (4 s16 values)
                for (size_t j = 0; j < 3; ++j) {
                    SwapU16(matData, 20 + j * 8 + 0);  // r
                    SwapU16(matData, 20 + j * 8 + 2);  // g
                    SwapU16(matData, 20 + j * 8 + 4);  // b
                    SwapU16(matData, 20 + j * 8 + 6);  // a
                }
                // tevKCols[4] at offset 44: each GXColor is 4 bytes (u32)
                for (size_t j = 0; j < 4; ++j) {
                    SwapU32(matData, 44 + j * 4);
                }
                // resNum at offset 60: u32 bitfield
                uint32_t resNum = ReadBE32(matData + 60);
                SwapU32(matData, 60);

                // After the Material header (64 bytes), there are variable-length arrays
                // TexMap array comes first: texMapNum entries, each 4 bytes (texIdx u16 + 2 bytes)
                uint8_t texMapNum = (resNum & 0xF);  // GetTexMapNum: bits 0-3
                size_t texMapArrayOffset = 64;
                for (size_t j = 0; j < texMapNum && texMapArrayOffset + j * 4 + 2 <= (matOffset - 8 + 200); ++j) {
                    SwapU16(matData, texMapArrayOffset + j * 4);  // TexMap.texIdx
                }
            }
        }
    }
    // txl1: TextureList structure: DataBlockHeader (8 bytes), texNum (u16), padding (u16)
    // Then inline Texture array (not via offsets): each Texture is 8 bytes (nameStrOffset u32 + type u8 + padding[3])
    else if (blockKind == txl1 && size >= 4) {
        uint16_t texNum = ReadBE16(data);
        SwapU16(data, 0);  // texNum

        // Texture array starts at offset 4 (after texNum + padding)
        // Each Texture: nameStrOffset (u32), type (u8), padding[3] = 8 bytes total
        size_t textureArrayOffset = 4;
        for (size_t i = 0; i < texNum && textureArrayOffset + i * 8 + 4 <= size; ++i) {
            SwapU32(data, textureArrayOffset + i * 8);  // Texture.nameStrOffset
        }
    }
    // fnl1: FontList structure: DataBlockHeader (8 bytes), fontNum (u16), padding (u16)
    // Then inline Font array (not via offsets): each Font is 8 bytes (nameStrOffset u32 + type u8 + padding[3])
    else if (blockKind == fnl1 && size >= 4) {
        uint16_t fontNum = ReadBE16(data);
        SwapU16(data, 0);  // fontNum

        // Font array starts at offset 4 (after fontNum + padding)
        // Each Font: nameStrOffset (u32), type (u8), padding[3] = 8 bytes total
        size_t fontArrayOffset = 4;
        for (size_t i = 0; i < fontNum && fontArrayOffset + i * 8 + 4 <= size; ++i) {
            SwapU32(data, fontArrayOffset + i * 8);  // Font.nameStrOffset
        }
    }
    // grp1: Group structure includes DataBlockHeader (8 bytes), then name[16], paneNum (u16), padding (u16), then offsets
    // Offsets are relative to Group structure start, so relative to 'data' we subtract 8
    else if (blockKind == grp1 && size >= 20) {
        uint16_t paneNum = ReadBE16(data + 16);
        SwapU16(data, 16);  // paneNum
        for (size_t i = 0; i < paneNum && (20 + i * 4) < size; ++i) {
            SwapU32(data, 20 + i * 4); // pane name offsets (already relative to block data in this case)
        }
    }
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseRlyt(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 20) {
        throw std::runtime_error("RLYT file size too small for header");
    }

    auto rlyt = std::make_shared<gcesfa::formats::RlytFile>();
    rlyt->sourceFile = meta.sourceFile.string();  // Store for debugging

    // Read File Header (20 bytes)
    rlyt->header.signature = reader.ReadUInt32();
    rlyt->header.byteOrder = reader.ReadUInt16();
    rlyt->header.version = reader.ReadUInt16();
    rlyt->header.fileSize = reader.ReadUInt32();
    rlyt->header.headerSize = reader.ReadUInt16();
    rlyt->header.dataBlocks = reader.ReadUInt16();

    if (rlyt->header.signature != 0x524C5954) { // 'RLYT'
        gcesfa::log(
            gcesfa::LogLevel::Warning,
            "[GCESFA] Non-RLYT signature 0x%08X in '%s'",
            rlyt->header.signature, meta.sourceFile.string().c_str());
    }

    // Read Blocks
    rlyt->blocks.reserve(rlyt->header.dataBlocks);
    uint32_t currentOffset = rlyt->header.headerSize;

    for (uint16_t i = 0; i < rlyt->header.dataBlocks; ++i) {
        if (currentOffset + 8 > meta.size) {
            break;
        }

        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        gcesfa::formats::RlytBlock block;
        block.kind = reader.ReadUInt32();
        block.size = reader.ReadUInt32();

        if (block.size < 8) {
            break;
        }

        uint32_t payloadSize = block.size - 8;
        uint32_t available = (meta.size > currentOffset + 8) ? (meta.size - (currentOffset + 8)) : 0;
        if (payloadSize > available) {
            payloadSize = available;
        }

        block.data.resize(payloadSize);
        if (payloadSize > 0) {
            reader.Read(reinterpret_cast<char*>(block.data.data()), static_cast<int32_t>(payloadSize));
        }

        rlyt->blocks.push_back(std::move(block));
        currentOffset += block.size;
    }

    gcesfa::log(
        gcesfa::LogLevel::Warning,
        "[GCESFA] *** RLYT PARSED: '%s' (%zu blocks)",
        meta.sourceFile.string().c_str(), rlyt->blocks.size());

    return rlyt;
}

void ExportRlyt(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto rlyt = std::static_pointer_cast<gcesfa::formats::RlytFile>(asset);
    bool swapToLE = (writer.GetEndianness() != esfa::bit::Endianness::Big);

    // Compute total file size
    uint32_t totalFileSize = rlyt->header.headerSize;
    for (const auto& block : rlyt->blocks) {
        totalFileSize += 8 + static_cast<uint32_t>(block.data.size());
    }

    // Write File Header
    gcesfa::utils::WriteFourCC(writer, rlyt->header.signature);
    writer.Write(rlyt->header.byteOrder);
    writer.Write(rlyt->header.version);
    writer.Write(totalFileSize);
    writer.Write(rlyt->header.headerSize);
    writer.Write(static_cast<uint16_t>(rlyt->blocks.size()));

    // Write Blocks
    for (auto block : rlyt->blocks) {
        uint32_t blockSize = 8 + static_cast<uint32_t>(block.data.size());

        gcesfa::utils::WriteFourCC(writer, block.kind);
        writer.Write(blockSize);

        if (!block.data.empty()) {
            if (swapToLE) {
                SwapRlytBlockData(block.kind, block.data.data(), block.data.size(), rlyt.get());
            }
            writer.Write(reinterpret_cast<char*>(block.data.data()), block.data.size());
        }
    }

    gcesfa::log(
        gcesfa::LogLevel::Warning,
        "[GCESFA] *** RLYT EXPORTED: '%s' - %zu blocks (total %u bytes)",
        rlyt->sourceFile.c_str(), rlyt->blocks.size(), totalFileSize);
}

} // namespace

namespace gcesfa::formats {

void RegisterRlyt(esfa::interface::Registry& registry)
{
    registry.RegisterReader("rlyt", ParseRlyt);
    registry.RegisterWriter("rlyt", ExportRlyt);
    registry.RegisterReader("brlyt", ParseRlyt);
    registry.RegisterWriter("brlyt", ExportRlyt);
}

} // namespace gcesfa::formats
