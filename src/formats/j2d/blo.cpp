/**
 * @file blo.cpp
 *
 * Parser and Serializer for Nintendo J2D Screen (.blo) layout files.
 *
 * References:
 *  - https://pikmintkb.com/wiki/BLO_file
 *  - https://github.com/arookas/blojob
 *  - https://github.com/RenolY2/pyblo2
 *  - JSystem J2DGraph specification (J2DScreen, J2DMaterialFactory, J2DPane)
 */

#include <cstring>
#include <algorithm>
#include <memory>
#include <vector>

#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "gcesfa/formats/j2d/blo.hpp"
#include "gcesfa/utils/writer_utils.hpp"
#include "gcesfa/utils/error_utils.hpp"

namespace {

using gcesfa::utils::WriteBytes;

void ReadPaneFields(esfa::binary::Reader& reader, gcesfa::formats::BloPaneInfo& pane)
{
    pane.connectParent = reader.ReadUInt16();
    pane.userFlags = reader.ReadUInt16();
    pane.visible = reader.ReadUByte();
    pane.basePosition = reader.ReadUByte();
    pane.reserved0E = reader.ReadUInt16();
    pane.infoTag = reader.ReadUInt64();
    pane.userInfoTag = reader.ReadUInt64();
    pane.width = reader.ReadSingle();
    pane.height = reader.ReadSingle();
    pane.scaleX = reader.ReadSingle();
    pane.scaleY = reader.ReadSingle();
    pane.rotateX = reader.ReadSingle();
    pane.rotateY = reader.ReadSingle();
    pane.rotateZ = reader.ReadSingle();
    pane.translateX = reader.ReadSingle();
    pane.translateY = reader.ReadSingle();
    pane.reserved44 = reader.ReadUInt32();
}

void ReadPaneInfo(esfa::binary::Reader& reader, gcesfa::formats::BloPaneInfo& pane)
{
    pane.tag = reader.ReadUInt32();
    pane.size = reader.ReadUInt32();
    ReadPaneFields(reader, pane);
}

using gcesfa::utils::WriteFourCC;
using gcesfa::utils::WriteEightCC;

void WritePaneFields(esfa::binary::Writer& writer, const gcesfa::formats::BloPaneInfo& pane)
{
    writer.Write(pane.connectParent);
    writer.Write(pane.userFlags);
    writer.Write(pane.visible);
    writer.Write(pane.basePosition);
    writer.Write(pane.reserved0E);
    WriteEightCC(writer, pane.infoTag);
    WriteEightCC(writer, pane.userInfoTag);
    writer.Write(pane.width);
    writer.Write(pane.height);
    writer.Write(pane.scaleX);
    writer.Write(pane.scaleY);
    writer.Write(pane.rotateX);
    writer.Write(pane.rotateY);
    writer.Write(pane.rotateZ);
    writer.Write(pane.translateX);
    writer.Write(pane.translateY);
    writer.Write(pane.reserved44);
}

void WritePaneInfo(esfa::binary::Writer& writer, const gcesfa::formats::BloPaneInfo& pane)
{
    WriteFourCC(writer, pane.tag);
    writer.Write(pane.size);
    WritePaneFields(writer, pane);
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseBlo(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& /*meta*/,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    auto blo = std::make_shared<gcesfa::formats::BloFile>();

    // 1. Read SCRN Header (32 bytes)
    blo->header.tag = reader.ReadUInt32();
    blo->header.type = reader.ReadUInt32();
    blo->header.fileSize = reader.ReadUInt32();
    blo->header.blockNum = reader.ReadUInt32();
    reader.Read(reinterpret_cast<char*>(blo->header.padding), 16);

    if (blo->header.tag != 0x5343524E) { // 'SCRN'
        throw std::runtime_error(
            "ParseBlo: Invalid signature " + gcesfa::utils::FormatFourCC(blo->header.tag) +
            ", expected 'SCRN' (0x5343524E)");
    }

    // 2. Read each block
    uint32_t currentBlockOffset = 32;
    for (uint32_t b = 0; b < blo->header.blockNum; ++b) {
        if (currentBlockOffset >= blo->header.fileSize) {
            break;
        }

        reader.Seek(currentBlockOffset, esfa::stream::SeekOffsetType::Start);
        uint32_t blockTag = reader.ReadUInt32();
        uint32_t blockSize = reader.ReadUInt32();

        if (blockSize < 8) {
            break;
        }

        uint32_t nextBlockOffset = currentBlockOffset + blockSize;

        gcesfa::formats::BloBlockItem item;
        item.tag = blockTag;

        // Non-blo2 files use generic block representation
        if (blo->header.type != 0x626C6F32) { // Not 'blo2'
            item.kind = gcesfa::formats::BloBlockKind::Generic;
            item.generic.tag = blockTag;
            item.generic.size = blockSize;
            if (blockSize > 8) {
                item.generic.data.resize(blockSize - 8);
                reader.Read(reinterpret_cast<char*>(item.generic.data.data()), static_cast<int32_t>(item.generic.data.size()));
            }
            blo->blocks.push_back(std::move(item));
            currentBlockOffset = nextBlockOffset;
            if (blockTag == 0x45585431) { // 'EXT1'
                break;
            }
            continue;
        }

        switch (blockTag) {
        case 0x494E4631: { // 'INF1'
            item.kind = gcesfa::formats::BloBlockKind::Inf1;
            item.inf1.tag = blockTag;
            item.inf1.size = blockSize;
            item.inf1.width = reader.ReadUInt16();
            item.inf1.height = reader.ReadUInt16();
            reader.Read(reinterpret_cast<char*>(item.inf1.color), 4);
            if (blockSize > 16) {
                item.inf1.extra.resize(blockSize - 16);
                reader.Read(reinterpret_cast<char*>(item.inf1.extra.data()), static_cast<int32_t>(item.inf1.extra.size()));
            }
            break;
        }

        case 0x54455831:   // 'TEX1'
        case 0x464E5431: { // 'FNT1'
            item.kind = (blockTag == 0x54455831) ? gcesfa::formats::BloBlockKind::Tex1 : gcesfa::formats::BloBlockKind::Fnt1;
            item.resRef.tag = blockTag;
            item.resRef.size = blockSize;
            item.resRef.count = reader.ReadUInt16();
            item.resRef.padding = reader.ReadUInt16();
            item.resRef.stringBlockOffset = reader.ReadUInt32();
            if (blockSize > 16) {
                item.resRef.data.resize(blockSize - 16);
                reader.Read(reinterpret_cast<char*>(item.resRef.data.data()), static_cast<int32_t>(item.resRef.data.size()));
            }
            break;
        }

        case 0x4D415431: { // 'MAT1'
            item.kind = gcesfa::formats::BloBlockKind::Mat1;
            item.mat1.tag = blockTag;
            item.mat1.size = blockSize;
            item.mat1.materialNum = reader.ReadUInt16();
            item.mat1.padding = reader.ReadUInt16();

            for (int i = 0; i < 23; ++i) {
                item.mat1.offsets[i] = reader.ReadUInt32();
            }

            // Read raw remainder of MAT1 block to parse sub-tables
            std::vector<uint8_t> matPayload(blockSize > 0x68 ? (blockSize - 0x68) : 0);
            if (!matPayload.empty()) {
                reader.Read(reinterpret_cast<char*>(matPayload.data()), static_cast<int32_t>(matPayload.size()));
            }

            auto getSectionEnd = [&](uint32_t offset) -> uint32_t {
                uint32_t best = blockSize;
                for (int i = 0; i < 23; ++i) {
                    if (item.mat1.offsets[i] > offset && item.mat1.offsets[i] < best) {
                        best = item.mat1.offsets[i];
                    }
                }
                return best;
            };

            std::vector<uint32_t> claimedOffsets;
            auto getSlice = [&](uint32_t offset) -> std::pair<const uint8_t*, uint32_t> {
                if (offset == 0 || offset < 0x68 || offset >= blockSize) {
                    return {nullptr, 0};
                }
                if (std::find(claimedOffsets.begin(), claimedOffsets.end(), offset) != claimedOffsets.end()) {
                    return {nullptr, 0};
                }
                claimedOffsets.push_back(offset);
                uint32_t endOff = getSectionEnd(offset);
                uint32_t localOff = offset - 0x68;
                uint32_t len = (endOff > offset) ? (endOff - offset) : 0;
                if (localOff + len > matPayload.size()) {
                    len = static_cast<uint32_t>(matPayload.size() - localOff);
                }
                return {matPayload.data() + localOff, len};
            };

            // 1. InitData (0x0C -> offsets[0])
            if (item.mat1.offsets[0] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[0]);
                uint32_t count = len / 0xE8;
                item.mat1.initData.resize(count);
                for (uint32_t i = 0; i < count; ++i) {
                    const uint8_t* entryPtr = ptr + i * 0xE8;
                    auto& init = item.mat1.initData[i];
                    init.materialMode = entryPtr[0];
                    init.cullModeIndex = entryPtr[1];
                    init.colorChanNumIndex = entryPtr[2];
                    init.texGenNumIndex = entryPtr[3];
                    init.tevStageNumIndex = entryPtr[4];
                    init.ditherIndex = entryPtr[5];
                    init.materialAlphaCalc = entryPtr[6];
                    init.reserved07 = entryPtr[7];

                    auto readU16BE = [](const uint8_t* p) -> uint16_t {
                        return static_cast<uint16_t>((p[0] << 8) | p[1]);
                    };

                    for (int j = 0; j < 2; ++j) init.matColorIndices[j] = readU16BE(entryPtr + 8 + j * 2);
                    for (int j = 0; j < 4; ++j) init.colorChanIndices[j] = readU16BE(entryPtr + 12 + j * 2);
                    for (int j = 0; j < 8; ++j) init.texCoordIndices[j] = readU16BE(entryPtr + 20 + j * 2);
                    for (int j = 0; j < 10; ++j) init.texMtxIndices[j] = readU16BE(entryPtr + 36 + j * 2);
                    for (int j = 0; j < 8; ++j) init.texNoIndices[j] = readU16BE(entryPtr + 56 + j * 2);
                    init.fontNoIndex = readU16BE(entryPtr + 72);
                    for (int j = 0; j < 4; ++j) init.tevKColorIndices[j] = readU16BE(entryPtr + 74 + j * 2);
                    std::memcpy(init.tevKColorSel, entryPtr + 82, 16);
                    std::memcpy(init.tevKAlphaSel, entryPtr + 98, 16);
                    for (int j = 0; j < 16; ++j) init.tevOrderIndices[j] = readU16BE(entryPtr + 114 + j * 2);
                    for (int j = 0; j < 4; ++j) init.tevColorIndices[j] = readU16BE(entryPtr + 146 + j * 2);
                    for (int j = 0; j < 16; ++j) init.tevStageIndices[j] = readU16BE(entryPtr + 154 + j * 2);
                    for (int j = 0; j < 16; ++j) init.tevSwapModeIndices[j] = readU16BE(entryPtr + 186 + j * 2);
                    for (int j = 0; j < 4; ++j) init.tevSwapModeTableIndices[j] = readU16BE(entryPtr + 218 + j * 2);
                    init.alphaCompIndex = readU16BE(entryPtr + 226);
                    init.blendIndex = readU16BE(entryPtr + 228);
                    init.reservedE6 = readU16BE(entryPtr + 230);
                }
            }

            // 2. MatIndices (0x10 -> offsets[1])
            if (item.mat1.offsets[1] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[1]);
                uint32_t count = len / 2;
                item.mat1.matIndices.resize(count);
                for (uint32_t i = 0; i < count; ++i) {
                    item.mat1.matIndices[i] = static_cast<uint16_t>((ptr[i * 2] << 8) | ptr[i * 2 + 1]);
                }
            }

            // 3. ResNTAB (0x14 -> offsets[2])
            if (item.mat1.offsets[2] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[2]);
                item.mat1.resNTAB.assign(ptr, ptr + len);
            }

            // 4. IndData (0x18 -> offsets[3])
            if (item.mat1.offsets[3] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[3]);
                item.mat1.indData.assign(ptr, ptr + len);
            }

            // 5. CullModes (0x1C -> offsets[4])
            if (item.mat1.offsets[4] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[4]);
                uint32_t count = len / 4;
                item.mat1.cullModes.resize(count);
                for (uint32_t i = 0; i < count; ++i) {
                    item.mat1.cullModes[i] = (static_cast<uint32_t>(ptr[i * 4]) << 24) |
                                            (static_cast<uint32_t>(ptr[i * 4 + 1]) << 16) |
                                            (static_cast<uint32_t>(ptr[i * 4 + 2]) << 8) |
                                            (static_cast<uint32_t>(ptr[i * 4 + 3]));
                }
            }

            // 6. MatColors (0x20 -> offsets[5])
            if (item.mat1.offsets[5] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[5]);
                item.mat1.matColors.assign(ptr, ptr + len);
            }

            // 7. ColorChanNum (0x24 -> offsets[6])
            if (item.mat1.offsets[6] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[6]);
                item.mat1.colorChanNum.assign(ptr, ptr + len);
            }

            // 8. ColorChanInfo (0x28 -> offsets[7])
            if (item.mat1.offsets[7] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[7]);
                item.mat1.colorChanInfo.assign(ptr, ptr + len);
            }

            // 9. TexGenNum (0x2C -> offsets[8])
            if (item.mat1.offsets[8] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[8]);
                item.mat1.texGenNum.assign(ptr, ptr + len);
            }

            // 10. TexCoordInfo (0x30 -> offsets[9])
            if (item.mat1.offsets[9] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[9]);
                item.mat1.texCoordInfo.assign(ptr, ptr + len);
            }

            // 11. TexMtxInfo (0x34 -> offsets[10])
            if (item.mat1.offsets[10] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[10]);
                uint32_t count = len / 0x24;
                item.mat1.texMtxInfo.resize(count);
                for (uint32_t i = 0; i < count; ++i) {
                    const uint8_t* e = ptr + i * 0x24;
                    auto& t = item.mat1.texMtxInfo[i];
                    t.texMtxType = e[0];
                    t.center = e[1];
                    t.padding = static_cast<uint16_t>((e[2] << 8) | e[3]);
                    auto readFloatBE = [](const uint8_t* p) -> float {
                        uint32_t u = (static_cast<uint32_t>(p[0]) << 24) |
                                     (static_cast<uint32_t>(p[1]) << 16) |
                                     (static_cast<uint32_t>(p[2]) << 8) |
                                     (static_cast<uint32_t>(p[3]));
                        float f = 0.0f;
                        std::memcpy(&f, &u, 4);
                        return f;
                    };
                    t.scaleX = readFloatBE(e + 4);
                    t.scaleY = readFloatBE(e + 8);
                    t.rot = readFloatBE(e + 12);
                    t.transX = readFloatBE(e + 16);
                    t.transY = readFloatBE(e + 20);
                    t.centerS = readFloatBE(e + 24);
                    t.centerT = readFloatBE(e + 28);
                    t.centerW = readFloatBE(e + 32);
                }
            }

            // 12. TexNumbers (0x38 -> offsets[11])
            if (item.mat1.offsets[11] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[11]);
                uint32_t count = len / 2;
                item.mat1.texNumbers.resize(count);
                for (uint32_t i = 0; i < count; ++i) {
                    item.mat1.texNumbers[i] = static_cast<uint16_t>((ptr[i * 2] << 8) | ptr[i * 2 + 1]);
                }
            }

            // 13. FontNumbers (0x3C -> offsets[12])
            if (item.mat1.offsets[12] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[12]);
                uint32_t count = len / 2;
                item.mat1.fontNumbers.resize(count);
                for (uint32_t i = 0; i < count; ++i) {
                    item.mat1.fontNumbers[i] = static_cast<uint16_t>((ptr[i * 2] << 8) | ptr[i * 2 + 1]);
                }
            }

            // 14. TevOrderInfo (0x40 -> offsets[13])
            if (item.mat1.offsets[13] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[13]);
                item.mat1.tevOrderInfo.assign(ptr, ptr + len);
            }

            // 15. TevColors (0x44 -> offsets[14])
            if (item.mat1.offsets[14] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[14]);
                uint32_t count = len / 2;
                item.mat1.tevColors.resize(count);
                for (uint32_t i = 0; i < count; ++i) {
                    item.mat1.tevColors[i] = static_cast<int16_t>((ptr[i * 2] << 8) | ptr[i * 2 + 1]);
                }
            }

            // 16. TevKColors (0x48 -> offsets[15])
            if (item.mat1.offsets[15] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[15]);
                item.mat1.tevKColors.assign(ptr, ptr + len);
            }

            // 17. TevStageNum (0x4C -> offsets[16])
            if (item.mat1.offsets[16] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[16]);
                item.mat1.tevStageNum.assign(ptr, ptr + len);
            }

            // 18. TevStageInfo (0x50 -> offsets[17])
            if (item.mat1.offsets[17] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[17]);
                item.mat1.tevStageInfo.assign(ptr, ptr + len);
            }

            // 19. TevSwapModeInfo (0x54 -> offsets[18])
            if (item.mat1.offsets[18] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[18]);
                item.mat1.tevSwapModeInfo.assign(ptr, ptr + len);
            }

            // 20. TevSwapModeTableInfo (0x58 -> offsets[19])
            if (item.mat1.offsets[19] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[19]);
                item.mat1.tevSwapModeTableInfo.assign(ptr, ptr + len);
            }

            // 21. AlphaCompInfo (0x5C -> offsets[20])
            if (item.mat1.offsets[20] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[20]);
                item.mat1.alphaCompInfo.assign(ptr, ptr + len);
            }

            // 22. BlendInfo (0x60 -> offsets[21])
            if (item.mat1.offsets[21] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[21]);
                item.mat1.blendInfo.assign(ptr, ptr + len);
            }

            // 23. Dither (0x64 -> offsets[22])
            if (item.mat1.offsets[22] != 0) {
                auto [ptr, len] = getSlice(item.mat1.offsets[22]);
                item.mat1.dither.assign(ptr, ptr + len);
            }

            // Extra padding
            uint32_t maxEnd = 0x68;
            for (int i = 0; i < 23; ++i) {
                if (item.mat1.offsets[i] != 0) {
                    uint32_t endOff = getSectionEnd(item.mat1.offsets[i]);
                    if (endOff > maxEnd) {
                        maxEnd = endOff;
                    }
                }
            }
            if (blockSize > maxEnd && (maxEnd - 0x68) <= matPayload.size()) {
                uint32_t padLen = blockSize - maxEnd;
                uint32_t padOff = maxEnd - 0x68;
                if (padOff + padLen <= matPayload.size()) {
                    item.mat1.extraPadding.assign(matPayload.data() + padOff, matPayload.data() + padOff + padLen);
                }
            }

            break;
        }

        case 0x50414E32: { // 'PAN2'
            item.kind = gcesfa::formats::BloBlockKind::Pan2;
            item.pan2.tag = blockTag;
            item.pan2.size = blockSize;
            ReadPaneFields(reader, item.pan2);
            break;
        }

        case 0x50494332: { // 'PIC2'
            item.kind = gcesfa::formats::BloBlockKind::Pic2;
            item.pic2.tag = blockTag;
            item.pic2.size = blockSize;
            ReadPaneInfo(reader, item.pic2.pane);
            item.pic2.reserved00 = reader.ReadUInt16();
            item.pic2.materialNum = reader.ReadUInt16();
            item.pic2.materialIndex = reader.ReadUInt16();
            item.pic2.reserved06 = reader.ReadUInt16();
            for (int i = 0; i < 4; ++i) item.pic2.textureBindingIDs[i] = reader.ReadUInt16();
            for (int i = 0; i < 4; ++i) {
                item.pic2.cornerOffsets[i][0] = reader.ReadInt16();
                item.pic2.cornerOffsets[i][1] = reader.ReadInt16();
            }
            for (int i = 0; i < 4; ++i) {
                reader.Read(reinterpret_cast<char*>(item.pic2.cornerColors[i]), 4);
            }
            break;
        }

        case 0x54425832: { // 'TBX2'
            item.kind = gcesfa::formats::BloBlockKind::Tbx2;
            item.tbx2.tag = blockTag;
            item.tbx2.size = blockSize;
            ReadPaneInfo(reader, item.tbx2.pane);
            item.tbx2.reserved00 = reader.ReadUInt16();
            item.tbx2.reserved02 = reader.ReadUInt16();
            item.tbx2.materialNum = reader.ReadUInt16();
            item.tbx2.charSpace = reader.ReadInt16();
            item.tbx2.lineSpace = reader.ReadInt16();
            item.tbx2.fontSizeX = reader.ReadUInt16();
            item.tbx2.fontSizeY = reader.ReadUInt16();
            item.tbx2.hBind = reader.ReadUByte();
            item.tbx2.vBind = reader.ReadUByte();
            reader.Read(reinterpret_cast<char*>(item.tbx2.charColor), 4);
            reader.Read(reinterpret_cast<char*>(item.tbx2.gradColor), 4);
            item.tbx2.connected = reader.ReadUByte();
            reader.Read(reinterpret_cast<char*>(item.tbx2.reserved19), 3);
            item.tbx2.textLength = reader.ReadUInt16();
            item.tbx2.reserved1E = reader.ReadUInt16();

            uint32_t headerRead = 8 + 0x48 + 0x20;
            if (blockSize > headerRead) {
                item.tbx2.stringData.resize(blockSize - headerRead);
                reader.Read(reinterpret_cast<char*>(item.tbx2.stringData.data()), static_cast<int32_t>(item.tbx2.stringData.size()));
            }
            break;
        }

        case 0x57494E32: { // 'WIN2'
            item.kind = gcesfa::formats::BloBlockKind::Win2;
            item.win2.tag = blockTag;
            item.win2.size = blockSize;
            ReadPaneInfo(reader, item.win2.pane);
            for (int i = 0; i < 4; ++i) item.win2.frameTextures[i] = reader.ReadUInt32();
            for (int i = 0; i < 4; ++i) item.win2.frameMaterialIndices[i] = reader.ReadUInt16();
            item.win2.wrapMode = reader.ReadUByte();
            item.win2.reserved19 = reader.ReadUByte();
            item.win2.contentX = reader.ReadUInt16();
            item.win2.contentY = reader.ReadUInt16();
            item.win2.contentWidth = reader.ReadUInt16();
            item.win2.contentHeight = reader.ReadUInt16();
            item.win2.materialNum = reader.ReadUInt16();
            item.win2.contentsMaterialIndex = reader.ReadUInt16();
            item.win2.reserved26 = reader.ReadUInt16();
            for (int i = 0; i < 4; ++i) item.win2.frameTextureIDs[i] = reader.ReadUInt16();
            for (int i = 0; i < 4; ++i) reader.Read(reinterpret_cast<char*>(item.win2.cornerColors[i]), 4);
            break;
        }

        // Those are Begin and End blocks. They contain no useful data so we can just skip them.
        case 0x42474E31: // 'BGN1'
        case 0x454E4431: // 'END1'
        default: {
            item.kind = gcesfa::formats::BloBlockKind::Generic;
            item.generic.tag = blockTag;
            item.generic.size = blockSize;
            if (blockSize > 8) {
                item.generic.data.resize(blockSize - 8);
                reader.Read(reinterpret_cast<char*>(item.generic.data.data()), static_cast<int32_t>(item.generic.data.size()));
            }
            break;
        }
        }

        blo->blocks.push_back(std::move(item));
        currentBlockOffset = nextBlockOffset;
        if (blockTag == 0x45585431) { // 'EXT1'
            break;
        }
    }

    return blo;
}

void ExportBlo(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto blo = std::static_pointer_cast<gcesfa::formats::BloFile>(asset);

    // 1. Calculate File Size aligned to 32 bytes
    uint32_t totalFileSize = 32;
    for (const auto& item : blo->blocks) {
        switch (item.kind) {
        case gcesfa::formats::BloBlockKind::Inf1:
            totalFileSize += item.inf1.size;
            break;
        case gcesfa::formats::BloBlockKind::Tex1:
        case gcesfa::formats::BloBlockKind::Fnt1:
            totalFileSize += item.resRef.size;
            break;
        case gcesfa::formats::BloBlockKind::Mat1:
            totalFileSize += item.mat1.size;
            break;
        case gcesfa::formats::BloBlockKind::Pan2:
            totalFileSize += item.pan2.size;
            break;
        case gcesfa::formats::BloBlockKind::Pic2:
            totalFileSize += item.pic2.size;
            break;
        case gcesfa::formats::BloBlockKind::Tbx2:
            totalFileSize += item.tbx2.size;
            break;
        case gcesfa::formats::BloBlockKind::Win2:
            totalFileSize += item.win2.size;
            break;
        case gcesfa::formats::BloBlockKind::Generic:
            totalFileSize += item.generic.size;
            break;
        }
    }
    while (totalFileSize % 32 != 0) {
        totalFileSize++;
    }

    // 2. Write SCRN Header
    WriteFourCC(writer, blo->header.tag);
    WriteFourCC(writer, blo->header.type);
    writer.Write(totalFileSize);
    writer.Write(static_cast<uint32_t>(blo->blocks.size()));
    WriteBytes(writer, blo->header.padding, 16);

    // 3. Write each block
    for (const auto& item : blo->blocks) {
        switch (item.kind) {
        case gcesfa::formats::BloBlockKind::Inf1: {
            WriteFourCC(writer, item.inf1.tag);
            writer.Write(item.inf1.size);
            writer.Write(item.inf1.width);
            writer.Write(item.inf1.height);
            WriteBytes(writer, item.inf1.color, 4);
            if (!item.inf1.extra.empty()) {
                WriteBytes(writer, item.inf1.extra.data(), item.inf1.extra.size());
            }
            break;
        }

        case gcesfa::formats::BloBlockKind::Tex1:
        case gcesfa::formats::BloBlockKind::Fnt1: {
            WriteFourCC(writer, item.resRef.tag);
            writer.Write(item.resRef.size);
            writer.Write(item.resRef.count);
            writer.Write(item.resRef.padding);
            writer.Write(item.resRef.stringBlockOffset);

            if (!item.resRef.data.empty()) {
                const uint8_t* ptr = item.resRef.data.data();
                uint32_t len = static_cast<uint32_t>(item.resRef.data.size());
                if (len >= 2) {
                    uint16_t count = static_cast<uint16_t>((ptr[0] << 8) | ptr[1]);
                    writer.Write(count);
                    for (uint16_t i = 0; i < count; ++i) {
                        if (2 + i * 2 + 2 <= len) {
                            uint16_t off = static_cast<uint16_t>((ptr[2 + i * 2] << 8) | ptr[2 + i * 2 + 1]);
                            writer.Write(off);
                        }
                    }
                    uint32_t headerLen = 2 + count * 2;
                    if (len > headerLen) {
                        WriteBytes(writer, ptr + headerLen, len - headerLen);
                    }
                } else {
                    WriteBytes(writer, ptr, len);
                }
            }
            break;
        }

        case gcesfa::formats::BloBlockKind::Mat1: {
            WriteFourCC(writer, item.mat1.tag);
            writer.Write(item.mat1.size);
            writer.Write(item.mat1.materialNum);
            writer.Write(item.mat1.padding);

            for (int i = 0; i < 23; ++i) {
                writer.Write(item.mat1.offsets[i]);
            }

            // InitData
            for (const auto& init : item.mat1.initData) {
                writer.Write(init.materialMode);
                writer.Write(init.cullModeIndex);
                writer.Write(init.colorChanNumIndex);
                writer.Write(init.texGenNumIndex);
                writer.Write(init.tevStageNumIndex);
                writer.Write(init.ditherIndex);
                writer.Write(init.materialAlphaCalc);
                writer.Write(init.reserved07);

                for (int j = 0; j < 2; ++j) writer.Write(init.matColorIndices[j]);
                for (int j = 0; j < 4; ++j) writer.Write(init.colorChanIndices[j]);
                for (int j = 0; j < 8; ++j) writer.Write(init.texCoordIndices[j]);
                for (int j = 0; j < 10; ++j) writer.Write(init.texMtxIndices[j]);
                for (int j = 0; j < 8; ++j) writer.Write(init.texNoIndices[j]);
                writer.Write(init.fontNoIndex);
                for (int j = 0; j < 4; ++j) writer.Write(init.tevKColorIndices[j]);
                WriteBytes(writer, init.tevKColorSel, 16);
                WriteBytes(writer, init.tevKAlphaSel, 16);
                for (int j = 0; j < 16; ++j) writer.Write(init.tevOrderIndices[j]);
                for (int j = 0; j < 4; ++j) writer.Write(init.tevColorIndices[j]);
                for (int j = 0; j < 16; ++j) writer.Write(init.tevStageIndices[j]);
                for (int j = 0; j < 16; ++j) writer.Write(init.tevSwapModeIndices[j]);
                for (int j = 0; j < 4; ++j) writer.Write(init.tevSwapModeTableIndices[j]);
                writer.Write(init.alphaCompIndex);
                writer.Write(init.blendIndex);
                writer.Write(init.reservedE6);
            }

            // MatIndices
            for (uint16_t index : item.mat1.matIndices) {
                writer.Write(index);
            }

            // ResNTAB
            if (!item.mat1.resNTAB.empty()) {
                const uint8_t* ptr = item.mat1.resNTAB.data();
                uint32_t len = static_cast<uint32_t>(item.mat1.resNTAB.size());
                if (len >= 4) {
                    uint16_t entryNum = static_cast<uint16_t>((ptr[0] << 8) | ptr[1]);
                    uint16_t pad = static_cast<uint16_t>((ptr[2] << 8) | ptr[3]);
                    writer.Write(entryNum);
                    writer.Write(pad);
                    uint32_t entryBytes = entryNum * 4;
                    for (uint16_t e = 0; e < entryNum; ++e) {
                        if (4 + e * 4 + 4 <= len) {
                            uint16_t hash = static_cast<uint16_t>((ptr[4 + e * 4] << 8) | ptr[4 + e * 4 + 1]);
                            uint16_t offs = static_cast<uint16_t>((ptr[4 + e * 4 + 2] << 8) | ptr[4 + e * 4 + 3]);
                            writer.Write(hash);
                            writer.Write(offs);
                        }
                    }
                    if (len > (4 + entryBytes)) {
                        WriteBytes(writer, ptr + 4 + entryBytes, len - (4 + entryBytes));
                    }
                } else {
                    WriteBytes(writer, ptr, len);
                }
            }

            // IndData
            if (!item.mat1.indData.empty()) {
                const uint8_t* indPtr = item.mat1.indData.data();
                const size_t indLen = item.mat1.indData.size();
                const size_t entryCount = item.mat1.materialNum;
                const size_t entrySize = entryCount ? indLen / entryCount : 0;
                constexpr size_t kIndMtxOffset = 0x0C;
                constexpr size_t kIndMtxStride = 0x1C;
                constexpr size_t kIndMtxCount = 3;
                constexpr size_t kIndMtxFloats = 6;
                if (entrySize >= kIndMtxOffset + kIndMtxStride * kIndMtxCount && entrySize * entryCount == indLen) {
                    for (size_t e = 0; e < entryCount; ++e) {
                        const uint8_t* entry = indPtr + e * entrySize;
                        WriteBytes(writer, entry, kIndMtxOffset);
                        for (size_t m = 0; m < kIndMtxCount; ++m) {
                            const uint8_t* mtx = entry + kIndMtxOffset + m * kIndMtxStride;
                            for (size_t f = 0; f < kIndMtxFloats; ++f) {
                                const uint8_t* p = mtx + f * 4;
                                uint32_t u = (static_cast<uint32_t>(p[0]) << 24) |
                                             (static_cast<uint32_t>(p[1]) << 16) |
                                             (static_cast<uint32_t>(p[2]) << 8) |
                                             (static_cast<uint32_t>(p[3]));
                                float value = 0.0f;
                                std::memcpy(&value, &u, 4);
                                writer.Write(value);
                            }
                            WriteBytes(writer, mtx + kIndMtxFloats * 4, kIndMtxStride - kIndMtxFloats * 4);
                        }
                        const size_t used = kIndMtxOffset + kIndMtxStride * kIndMtxCount;
                        WriteBytes(writer, entry + used, entrySize - used);
                    }
                } else {
                    WriteBytes(writer, indPtr, indLen);
                }
            }

            // CullModes
            for (uint32_t cm : item.mat1.cullModes) {
                writer.Write(cm);
            }

            // MatColors
            if (!item.mat1.matColors.empty()) {
                WriteBytes(writer, item.mat1.matColors.data(), item.mat1.matColors.size());
            }

            // ColorChanNum
            if (!item.mat1.colorChanNum.empty()) {
                WriteBytes(writer, item.mat1.colorChanNum.data(), item.mat1.colorChanNum.size());
            }

            // ColorChanInfo
            if (!item.mat1.colorChanInfo.empty()) {
                WriteBytes(writer, item.mat1.colorChanInfo.data(), item.mat1.colorChanInfo.size());
            }

            // TexGenNum
            if (!item.mat1.texGenNum.empty()) {
                WriteBytes(writer, item.mat1.texGenNum.data(), item.mat1.texGenNum.size());
            }

            // TexCoordInfo
            if (!item.mat1.texCoordInfo.empty()) {
                WriteBytes(writer, item.mat1.texCoordInfo.data(), item.mat1.texCoordInfo.size());
            }

            // TexMtxInfo
            for (const auto& t : item.mat1.texMtxInfo) {
                writer.Write(t.texMtxType);
                writer.Write(t.center);
                writer.Write(t.padding);
                writer.Write(t.scaleX);
                writer.Write(t.scaleY);
                writer.Write(t.rot);
                writer.Write(t.transX);
                writer.Write(t.transY);
                writer.Write(t.centerS);
                writer.Write(t.centerT);
                writer.Write(t.centerW);
            }

            // TexNumbers
            for (uint16_t num : item.mat1.texNumbers) {
                writer.Write(num);
            }

            // FontNumbers
            for (uint16_t num : item.mat1.fontNumbers) {
                writer.Write(num);
            }

            // TevOrderInfo
            if (!item.mat1.tevOrderInfo.empty()) {
                WriteBytes(writer, item.mat1.tevOrderInfo.data(), item.mat1.tevOrderInfo.size());
            }

            // TevColors
            for (int16_t col : item.mat1.tevColors) {
                writer.Write(col);
            }

            // TevKColors
            if (!item.mat1.tevKColors.empty()) {
                WriteBytes(writer, item.mat1.tevKColors.data(), item.mat1.tevKColors.size());
            }

            // TevStageNum
            if (!item.mat1.tevStageNum.empty()) {
                WriteBytes(writer, item.mat1.tevStageNum.data(), item.mat1.tevStageNum.size());
            }

            // TevStageInfo
            if (!item.mat1.tevStageInfo.empty()) {
                WriteBytes(writer, item.mat1.tevStageInfo.data(), item.mat1.tevStageInfo.size());
            }

            // TevSwapModeInfo
            if (!item.mat1.tevSwapModeInfo.empty()) {
                WriteBytes(writer, item.mat1.tevSwapModeInfo.data(), item.mat1.tevSwapModeInfo.size());
            }

            // TevSwapModeTableInfo
            if (!item.mat1.tevSwapModeTableInfo.empty()) {
                WriteBytes(writer, item.mat1.tevSwapModeTableInfo.data(), item.mat1.tevSwapModeTableInfo.size());
            }

            // AlphaCompInfo
            if (!item.mat1.alphaCompInfo.empty()) {
                WriteBytes(writer, item.mat1.alphaCompInfo.data(), item.mat1.alphaCompInfo.size());
            }

            // BlendInfo
            if (!item.mat1.blendInfo.empty()) {
                WriteBytes(writer, item.mat1.blendInfo.data(), item.mat1.blendInfo.size());
            }

            // Dither
            if (!item.mat1.dither.empty()) {
                WriteBytes(writer, item.mat1.dither.data(), item.mat1.dither.size());
            }

            // Extra padding
            if (!item.mat1.extraPadding.empty()) {
                WriteBytes(writer, item.mat1.extraPadding.data(), item.mat1.extraPadding.size());
            }

            break;
        }

        case gcesfa::formats::BloBlockKind::Pan2: {
            WritePaneInfo(writer, item.pan2);
            break;
        }

        case gcesfa::formats::BloBlockKind::Pic2: {
            WriteFourCC(writer, item.pic2.tag);
            writer.Write(item.pic2.size);
            WritePaneInfo(writer, item.pic2.pane);
            writer.Write(item.pic2.reserved00);
            writer.Write(item.pic2.materialNum);
            writer.Write(item.pic2.materialIndex);
            writer.Write(item.pic2.reserved06);
            for (int i = 0; i < 4; ++i) writer.Write(item.pic2.textureBindingIDs[i]);
            for (int i = 0; i < 4; ++i) {
                writer.Write(item.pic2.cornerOffsets[i][0]);
                writer.Write(item.pic2.cornerOffsets[i][1]);
            }
            for (int i = 0; i < 4; ++i) {
                WriteBytes(writer, item.pic2.cornerColors[i], 4);
            }
            break;
        }

        case gcesfa::formats::BloBlockKind::Tbx2: {
            WriteFourCC(writer, item.tbx2.tag);
            writer.Write(item.tbx2.size);
            WritePaneInfo(writer, item.tbx2.pane);
            writer.Write(item.tbx2.reserved00);
            writer.Write(item.tbx2.reserved02);
            writer.Write(item.tbx2.materialNum);
            writer.Write(item.tbx2.charSpace);
            writer.Write(item.tbx2.lineSpace);
            writer.Write(item.tbx2.fontSizeX);
            writer.Write(item.tbx2.fontSizeY);
            writer.Write(item.tbx2.hBind);
            writer.Write(item.tbx2.vBind);
            WriteBytes(writer, item.tbx2.charColor, 4);
            WriteBytes(writer, item.tbx2.gradColor, 4);
            writer.Write(item.tbx2.connected);
            WriteBytes(writer, item.tbx2.reserved19, 3);
            writer.Write(item.tbx2.textLength);
            writer.Write(item.tbx2.reserved1E);
            if (!item.tbx2.stringData.empty()) {
                WriteBytes(writer, item.tbx2.stringData.data(), item.tbx2.stringData.size());
            }
            break;
        }

        case gcesfa::formats::BloBlockKind::Win2: {
            WriteFourCC(writer, item.win2.tag);
            writer.Write(item.win2.size);
            WritePaneInfo(writer, item.win2.pane);
            for (int i = 0; i < 4; ++i) writer.Write(item.win2.frameTextures[i]);
            for (int i = 0; i < 4; ++i) writer.Write(item.win2.frameMaterialIndices[i]);
            writer.Write(item.win2.wrapMode);
            writer.Write(item.win2.reserved19);
            writer.Write(item.win2.contentX);
            writer.Write(item.win2.contentY);
            writer.Write(item.win2.contentWidth);
            writer.Write(item.win2.contentHeight);
            writer.Write(item.win2.materialNum);
            writer.Write(item.win2.contentsMaterialIndex);
            writer.Write(item.win2.reserved26);
            for (int i = 0; i < 4; ++i) writer.Write(item.win2.frameTextureIDs[i]);
            for (int i = 0; i < 4; ++i) WriteBytes(writer, item.win2.cornerColors[i], 4);
            break;
        }

        case gcesfa::formats::BloBlockKind::Generic: {
            WriteFourCC(writer, item.generic.tag);
            writer.Write(item.generic.size);
            if (!item.generic.data.empty()) {
                WriteBytes(writer, item.generic.data.data(), item.generic.data.size());
            }
            break;
        }
        }
    }

    uint32_t currentWritten = 32;
    for (const auto& item : blo->blocks) {
        switch (item.kind) {
        case gcesfa::formats::BloBlockKind::Inf1: currentWritten += item.inf1.size; break;
        case gcesfa::formats::BloBlockKind::Tex1:
        case gcesfa::formats::BloBlockKind::Fnt1: currentWritten += item.resRef.size; break;
        case gcesfa::formats::BloBlockKind::Mat1: currentWritten += item.mat1.size; break;
        case gcesfa::formats::BloBlockKind::Pan2: currentWritten += item.pan2.size; break;
        case gcesfa::formats::BloBlockKind::Pic2: currentWritten += item.pic2.size; break;
        case gcesfa::formats::BloBlockKind::Tbx2: currentWritten += item.tbx2.size; break;
        case gcesfa::formats::BloBlockKind::Win2: currentWritten += item.win2.size; break;
        case gcesfa::formats::BloBlockKind::Generic: currentWritten += item.generic.size; break;
        }
    }
    while (currentWritten < totalFileSize) {
        writer.Write(static_cast<uint8_t>(0));
        currentWritten++;
    }
}

} // anonymous namespace

void gcesfa::formats::RegisterBlo(esfa::interface::Registry& registry)
{
    registry.RegisterReader("blo", ParseBlo);
    registry.RegisterWriter("blo", ExportBlo);
    registry.RegisterReader("blo1", ParseBlo);
    registry.RegisterWriter("blo1", ExportBlo);
    registry.RegisterReader("blo2", ParseBlo);
    registry.RegisterWriter("blo2", ExportBlo);
}
