/**
 * @file bmd.cpp
 *
 * Parser and exporter for Nintendo J3D BMD and BDL 3D model formats.
 *
 * References:
 *  - https://wiki.cloudmodding.com/zgcn/BMD_and_BDL
 *  - JSystem J3DGraphLoader (J3DModelLoader.h, J3DModelFileData)
 */

#include "gcesfa/formats/audio/bmt.hpp"
#include "gcesfa/formats/j3d/bmd.hpp"
#include "gcesfa/utils/magic_utils.hpp"
#include "gcesfa/utils/writer_utils.hpp"
#include "gcesfa/utils/error_utils.hpp"

#include <algorithm>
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

#include "gcesfa/formats/j3d/j3d.hpp"

namespace {

std::shared_ptr<esfa::interface::ParsedAsset> ParseBmd(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 32) {
        throw std::runtime_error("BMD/BDL file size too small for header (minimum 32 bytes)");
    }

    auto bmd = std::make_shared<gcesfa::formats::BmdFile>();

    // 1. Read File Header (32 bytes)
    bmd->header.magic1 = reader.ReadUInt32();
    bmd->header.magic2 = reader.ReadUInt32();
    bmd->header.fileSize = reader.ReadUInt32();
    bmd->header.blockNum = reader.ReadUInt32();

    if (bmd->header.magic1 != 0x4A334431 && bmd->header.magic1 != 0x4A334432) { // 'J3D1' / 'J3D2'
        throw std::runtime_error(
            "ParseBmd: Invalid magic1 " + gcesfa::utils::FormatFourCC(bmd->header.magic1) +
            ", expected 'J3D1' / 'J3D2'");
    }

    for (size_t i = 0; i < 16; ++i) {
        bmd->header.svnRevision[i] = reader.ReadUByte();
    }

    // 2. Read Blocks
    bmd->blocks.reserve(bmd->header.blockNum);
    uint32_t currentOffset = 32;

    for (uint32_t i = 0; i < bmd->header.blockNum; ++i) {
        if (currentOffset + 8 > meta.size) {
            break;
        }

        reader.Seek(currentOffset, esfa::stream::SeekOffsetType::Start);
        gcesfa::formats::BmdBlock block;
        block.tag = reader.ReadUInt32();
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

        if (payloadSize > 0) {
            const uint8_t* p = block.data.data();
            switch (block.tag) {
            case 0x494E4631: // 'INF1'
                if (payloadSize >= 0x10) {
                    bmd->inf1.tag = block.tag;
                    bmd->inf1.size = block.size;
                    bmd->inf1.flags = gcesfa::utils::ReadBE16(p + 0x00);
                    bmd->inf1.padding = gcesfa::utils::ReadBE16(p + 0x02);
                    bmd->inf1.packetCount = gcesfa::utils::ReadBE32(p + 0x04);
                    bmd->inf1.vertexCount = gcesfa::utils::ReadBE32(p + 0x08);
                    bmd->inf1.hierarchyOffset = gcesfa::utils::ReadBE32(p + 0x0C);

                    if (bmd->inf1.hierarchyOffset >= 8 && bmd->inf1.hierarchyOffset - 8 < payloadSize) {
                        uint32_t off = bmd->inf1.hierarchyOffset - 8;
                        while (off + 4 <= payloadSize) {
                            gcesfa::formats::BmdHierarchyNode node;
                            node.type = static_cast<gcesfa::formats::BmdHierarchyType>(gcesfa::utils::ReadBE16(p + off));
                            node.data = gcesfa::utils::ReadBE16(p + off + 2);
                            bmd->hierarchy.push_back(node);
                            off += 4;
                            if (node.type == gcesfa::formats::BmdHierarchyType::Finish) {
                                break;
                            }
                        }
                    }
                }
                break;
            case 0x56545831: // 'VTX1'
                if (payloadSize >= 0x38) {
                    bmd->vtx1.tag = block.tag;
                    bmd->vtx1.size = block.size;
                    bmd->vtx1.formatTableOffset = gcesfa::utils::ReadBE32(p + 0x00);
                    bmd->vtx1.posOffset = gcesfa::utils::ReadBE32(p + 0x04);
                    bmd->vtx1.nrmOffset = gcesfa::utils::ReadBE32(p + 0x08);
                    bmd->vtx1.nbtOffset = gcesfa::utils::ReadBE32(p + 0x0C);
                    bmd->vtx1.clr0Offset = gcesfa::utils::ReadBE32(p + 0x10);
                    bmd->vtx1.clr1Offset = gcesfa::utils::ReadBE32(p + 0x14);
                    bmd->vtx1.tex0Offset = gcesfa::utils::ReadBE32(p + 0x18);
                    bmd->vtx1.tex1Offset = gcesfa::utils::ReadBE32(p + 0x1C);
                    bmd->vtx1.tex2Offset = gcesfa::utils::ReadBE32(p + 0x20);
                    bmd->vtx1.tex3Offset = gcesfa::utils::ReadBE32(p + 0x24);
                    bmd->vtx1.tex4Offset = gcesfa::utils::ReadBE32(p + 0x28);
                    bmd->vtx1.tex5Offset = gcesfa::utils::ReadBE32(p + 0x2C);
                    bmd->vtx1.tex6Offset = gcesfa::utils::ReadBE32(p + 0x30);
                    bmd->vtx1.tex7Offset = gcesfa::utils::ReadBE32(p + 0x34);
                }
                break;
            case 0x45565031: // 'EVP1'
                if (payloadSize >= 0x14) {
                    bmd->evp1.tag = block.tag;
                    bmd->evp1.size = block.size;
                    bmd->evp1.envelopeCount = gcesfa::utils::ReadBE16(p + 0x00);
                    bmd->evp1.padding = gcesfa::utils::ReadBE16(p + 0x02);
                    bmd->evp1.weightCountOffset = gcesfa::utils::ReadBE32(p + 0x04);
                    bmd->evp1.jointIndexOffset = gcesfa::utils::ReadBE32(p + 0x08);
                    bmd->evp1.weightOffset = gcesfa::utils::ReadBE32(p + 0x0C);
                    bmd->evp1.invBindMtxOffset = gcesfa::utils::ReadBE32(p + 0x10);
                }
                break;
            case 0x44525731: // 'DRW1'
                if (payloadSize >= 0x0C) {
                    bmd->drw1.tag = block.tag;
                    bmd->drw1.size = block.size;
                    bmd->drw1.matrixCount = gcesfa::utils::ReadBE16(p + 0x00);
                    bmd->drw1.padding = gcesfa::utils::ReadBE16(p + 0x02);
                    bmd->drw1.isWeightedOffset = gcesfa::utils::ReadBE32(p + 0x04);
                    bmd->drw1.matrixIndexOffset = gcesfa::utils::ReadBE32(p + 0x08);
                }
                break;
            case 0x4A4E5431: // 'JNT1'
                if (payloadSize >= 0x10) {
                    bmd->jnt1.tag = block.tag;
                    bmd->jnt1.size = block.size;
                    bmd->jnt1.jointCount = gcesfa::utils::ReadBE16(p + 0x00);
                    bmd->jnt1.padding = gcesfa::utils::ReadBE16(p + 0x02);
                    bmd->jnt1.jointDataOffset = gcesfa::utils::ReadBE32(p + 0x04);
                    bmd->jnt1.indexTableOffset = gcesfa::utils::ReadBE32(p + 0x08);
                    bmd->jnt1.nameTableOffset = gcesfa::utils::ReadBE32(p + 0x0C);

                    gcesfa::utils::ReadBEStructArray(p, payloadSize, bmd->jnt1.jointDataOffset, bmd->jnt1.jointCount, 0x40, bmd->joints,
                        [](const uint8_t* jp, gcesfa::formats::BmdJointData& j) {
                            j.kind = gcesfa::utils::ReadBE16(jp + 0x00);
                            j.ignoreParentScale = jp[0x02];
                            j.padding = jp[0x03];
                            j.scaleX = gcesfa::utils::ReadBEFloat(jp + 0x04);
                            j.scaleY = gcesfa::utils::ReadBEFloat(jp + 0x08);
                            j.scaleZ = gcesfa::utils::ReadBEFloat(jp + 0x0C);
                            j.rotX = static_cast<int16_t>(gcesfa::utils::ReadBE16(jp + 0x10));
                            j.rotY = static_cast<int16_t>(gcesfa::utils::ReadBE16(jp + 0x12));
                            j.rotZ = static_cast<int16_t>(gcesfa::utils::ReadBE16(jp + 0x14));
                            j.rotPadding = gcesfa::utils::ReadBE16(jp + 0x16);
                            j.transX = gcesfa::utils::ReadBEFloat(jp + 0x18);
                            j.transY = gcesfa::utils::ReadBEFloat(jp + 0x1C);
                            j.transZ = gcesfa::utils::ReadBEFloat(jp + 0x20);
                            j.radius = gcesfa::utils::ReadBEFloat(jp + 0x24);
                            j.bbMinX = gcesfa::utils::ReadBEFloat(jp + 0x28);
                            j.bbMinY = gcesfa::utils::ReadBEFloat(jp + 0x2C);
                            j.bbMinZ = gcesfa::utils::ReadBEFloat(jp + 0x30);
                            j.bbMaxX = gcesfa::utils::ReadBEFloat(jp + 0x34);
                            j.bbMaxY = gcesfa::utils::ReadBEFloat(jp + 0x38);
                            j.bbMaxZ = gcesfa::utils::ReadBEFloat(jp + 0x3C);
                        });
                }
                break;
            case 0x53485031: // 'SHP1'
                if (payloadSize >= 0x24) {
                    bmd->shp1.tag = block.tag;
                    bmd->shp1.size = block.size;
                    bmd->shp1.shapeCount = gcesfa::utils::ReadBE16(p + 0x00);
                    bmd->shp1.padding = gcesfa::utils::ReadBE16(p + 0x02);
                    bmd->shp1.shapeDataOffset = gcesfa::utils::ReadBE32(p + 0x04);
                    bmd->shp1.indexTableOffset = gcesfa::utils::ReadBE32(p + 0x08);
                    bmd->shp1.nameTableOffset = gcesfa::utils::ReadBE32(p + 0x0C);
                    bmd->shp1.attribTableOffset = gcesfa::utils::ReadBE32(p + 0x10);
                    bmd->shp1.mtxTableOffset = gcesfa::utils::ReadBE32(p + 0x14);
                    bmd->shp1.displayListOffset = gcesfa::utils::ReadBE32(p + 0x18);
                    bmd->shp1.mtxInitDataOffset = gcesfa::utils::ReadBE32(p + 0x1C);
                    bmd->shp1.packetTableOffset = gcesfa::utils::ReadBE32(p + 0x20);

                    gcesfa::utils::ReadBEStructArray(p, payloadSize, bmd->shp1.shapeDataOffset, bmd->shp1.shapeCount, 0x28, bmd->shapes,
                        [](const uint8_t* sp, gcesfa::formats::BmdShapeInitData& s) {
                            s.shapeType = static_cast<gcesfa::formats::BmdMatrixType>(sp[0x00]);
                            s.padding = sp[0x01];
                            s.mtxGroupNum = gcesfa::utils::ReadBE16(sp + 0x02);
                            s.attribOffset = gcesfa::utils::ReadBE16(sp + 0x04);
                            s.firstMtxData = gcesfa::utils::ReadBE16(sp + 0x06);
                            s.firstMtxGroup = gcesfa::utils::ReadBE16(sp + 0x08);
                            s.padding2 = gcesfa::utils::ReadBE16(sp + 0x0A);
                            s.radius = gcesfa::utils::ReadBEFloat(sp + 0x0C);
                            s.bbMinX = gcesfa::utils::ReadBEFloat(sp + 0x10);
                            s.bbMinY = gcesfa::utils::ReadBEFloat(sp + 0x14);
                            s.bbMinZ = gcesfa::utils::ReadBEFloat(sp + 0x18);
                            s.bbMaxX = gcesfa::utils::ReadBEFloat(sp + 0x1C);
                            s.bbMaxY = gcesfa::utils::ReadBEFloat(sp + 0x20);
                            s.bbMaxZ = gcesfa::utils::ReadBEFloat(sp + 0x24);
                        });
                }
                break;
            case 0x4D415433: // 'MAT3'
                if (payloadSize >= 0x7C) {
                    bmd->mat3.tag = block.tag;
                    bmd->mat3.size = block.size;
                    bmd->mat3.materialNum = gcesfa::utils::ReadBE16(p + 0x00);
                    bmd->mat3.padding = gcesfa::utils::ReadBE16(p + 0x02);
                    bmd->mat3.materialInitDataOffset = gcesfa::utils::ReadBE32(p + 0x04);
                    bmd->mat3.materialIdOffset = gcesfa::utils::ReadBE32(p + 0x08);
                    bmd->mat3.nameTableOffset = gcesfa::utils::ReadBE32(p + 0x0C);
                    bmd->mat3.indInitDataOffset = gcesfa::utils::ReadBE32(p + 0x10);
                    bmd->mat3.cullModeOffset = gcesfa::utils::ReadBE32(p + 0x14);
                    bmd->mat3.matColorOffset = gcesfa::utils::ReadBE32(p + 0x18);
                    bmd->mat3.colorChanNumOffset = gcesfa::utils::ReadBE32(p + 0x1C);
                    bmd->mat3.colorChanInfoOffset = gcesfa::utils::ReadBE32(p + 0x20);
                    bmd->mat3.ambColorOffset = gcesfa::utils::ReadBE32(p + 0x24);
                    bmd->mat3.lightOffset = gcesfa::utils::ReadBE32(p + 0x28);
                    bmd->mat3.texGenNumOffset = gcesfa::utils::ReadBE32(p + 0x2C);
                    bmd->mat3.texCoordInfoOffset = gcesfa::utils::ReadBE32(p + 0x30);
                    bmd->mat3.texCoord2InfoOffset = gcesfa::utils::ReadBE32(p + 0x34);
                    bmd->mat3.texMtxInfoOffset = gcesfa::utils::ReadBE32(p + 0x38);
                    bmd->mat3.postTexMtxInfoOffset = gcesfa::utils::ReadBE32(p + 0x3C);
                    bmd->mat3.texNoOffset = gcesfa::utils::ReadBE32(p + 0x40);
                    bmd->mat3.tevOrderInfoOffset = gcesfa::utils::ReadBE32(p + 0x44);
                    bmd->mat3.tevColorOffset = gcesfa::utils::ReadBE32(p + 0x48);
                    bmd->mat3.tevKColorOffset = gcesfa::utils::ReadBE32(p + 0x4C);
                    bmd->mat3.tevStageNumOffset = gcesfa::utils::ReadBE32(p + 0x50);
                    bmd->mat3.tevStageInfoOffset = gcesfa::utils::ReadBE32(p + 0x54);
                    bmd->mat3.tevSwapModeInfoOffset = gcesfa::utils::ReadBE32(p + 0x58);
                    bmd->mat3.tevSwapModeTableOffset = gcesfa::utils::ReadBE32(p + 0x5C);
                    bmd->mat3.fogInfoOffset = gcesfa::utils::ReadBE32(p + 0x60);
                    bmd->mat3.alphaCompInfoOffset = gcesfa::utils::ReadBE32(p + 0x64);
                    bmd->mat3.blendInfoOffset = gcesfa::utils::ReadBE32(p + 0x68);
                    bmd->mat3.zModeInfoOffset = gcesfa::utils::ReadBE32(p + 0x6C);
                    bmd->mat3.zCompLocOffset = gcesfa::utils::ReadBE32(p + 0x70);
                    bmd->mat3.ditherInfoOffset = gcesfa::utils::ReadBE32(p + 0x74);
                    bmd->mat3.nbtScaleOffset = gcesfa::utils::ReadBE32(p + 0x78);

                    gcesfa::utils::ReadBEStructArray(p, payloadSize, bmd->mat3.materialInitDataOffset, bmd->mat3.materialNum, 0x14C, bmd->materials,
                        [](const uint8_t* mp, gcesfa::formats::BmdMaterialEntry& m) {
                            m.peMode = mp[0x000];
                            m.cullModeIdx = mp[0x001];
                            m.numColorChanIdx = mp[0x002];
                            m.numTexGensIdx = mp[0x003];
                            m.numTevStagesIdx = mp[0x004];
                            m.zCompLocIdx = mp[0x005];
                            m.zModeIdx = mp[0x006];
                            m.ditherIdx = mp[0x007];

                            gcesfa::utils::ReadBEIndices(mp + 0x008, m.matColorIdx);
                            gcesfa::utils::ReadBEIndices(mp + 0x00C, m.chanControlIdx);
                            gcesfa::utils::ReadBEIndices(mp + 0x014, m.ambColorIdx);
                            gcesfa::utils::ReadBEIndices(mp + 0x018, m.lightIdx);
                            gcesfa::utils::ReadBEIndices(mp + 0x028, m.texGenIdx);
                            gcesfa::utils::ReadBEIndices(mp + 0x038, m.postTexGenIdx);
                            gcesfa::utils::ReadBEIndices(mp + 0x048, m.texMtxIdx);
                            gcesfa::utils::ReadBEIndices(mp + 0x05C, m.postTexMtxIdx);
                            gcesfa::utils::ReadBEIndices(mp + 0x084, m.texIdx);
                            gcesfa::utils::ReadBEIndices(mp + 0x094, m.tevKColorIdx);
                            std::memcpy(m.tevKColorSel.data(), mp + 0x09C, 16);
                            std::memcpy(m.tevKAlphaSel.data(), mp + 0x0AC, 16);
                            gcesfa::utils::ReadBEIndices(mp + 0x0BC, m.tevOrderIdx);
                            gcesfa::utils::ReadBEIndices(mp + 0x0DC, m.tevColorIdx);
                            gcesfa::utils::ReadBEIndices(mp + 0x0E4, m.tevStageIdx);
                            gcesfa::utils::ReadBEIndices(mp + 0x104, m.tevSwapModeIdx);
                            gcesfa::utils::ReadBEIndices(mp + 0x124, m.tevSwapTableIdx);
                            m.fogIdx = static_cast<int16_t>(gcesfa::utils::ReadBE16(mp + 0x144));
                            m.alphaCompIdx = static_cast<int16_t>(gcesfa::utils::ReadBE16(mp + 0x146));
                            m.blendIdx = static_cast<int16_t>(gcesfa::utils::ReadBE16(mp + 0x148));
                            m.nbtScaleIdx = static_cast<int16_t>(gcesfa::utils::ReadBE16(mp + 0x14A));
                        });
                }
                break;
            case 0x54455831: // 'TEX1'
                if (payloadSize >= 0x0C) {
                    bmd->tex1.tag = block.tag;
                    bmd->tex1.size = block.size;
                    bmd->tex1.textureCount = gcesfa::utils::ReadBE16(p + 0x00);
                    bmd->tex1.padding = gcesfa::utils::ReadBE16(p + 0x02);
                    bmd->tex1.textureHeaderOffset = gcesfa::utils::ReadBE32(p + 0x04);
                    bmd->tex1.nameTableOffset = gcesfa::utils::ReadBE32(p + 0x08);

                    gcesfa::utils::ReadBEStructArray(p, payloadSize, bmd->tex1.textureHeaderOffset, bmd->tex1.textureCount, 0x20, bmd->textureHeaders,
                        [](const uint8_t* tp, gcesfa::formats::BmdTextureHeader& t) {
                            t.format = tp[0x00];
                            t.alphaSetting = tp[0x01];
                            t.width = gcesfa::utils::ReadBE16(tp + 0x02);
                            t.height = gcesfa::utils::ReadBE16(tp + 0x04);
                            t.wrapS = tp[0x06];
                            t.wrapT = tp[0x07];
                            t.palFormat = tp[0x08];
                            t.padding09 = tp[0x09];
                            t.paletteEntryNum = gcesfa::utils::ReadBE16(tp + 0x0A);
                            t.paletteOffset = gcesfa::utils::ReadBE32(tp + 0x0C);
                            t.minFilter = tp[0x10];
                            t.magFilter = tp[0x11];
                            t.minLod = tp[0x12];
                            t.maxLod = tp[0x13];
                            t.mipmapCount = tp[0x14];
                            t.padding15 = tp[0x15];
                            t.lodBias = static_cast<int16_t>(gcesfa::utils::ReadBE16(tp + 0x16));
                            t.imageDataOffset = gcesfa::utils::ReadBE32(tp + 0x18);
                        });
                }
                break;
            case 0x4D444C33: // 'MDL3'
                if (payloadSize >= 0x1C) {
                    bmd->mdl3.tag = block.tag;
                    bmd->mdl3.size = block.size;
                    bmd->mdl3.materialCount = gcesfa::utils::ReadBE16(p + 0x00);
                    bmd->mdl3.padding = gcesfa::utils::ReadBE16(p + 0x02);
                    bmd->mdl3.dlEntryOffset = gcesfa::utils::ReadBE32(p + 0x04);
                    bmd->mdl3.patchInfoOffset = gcesfa::utils::ReadBE32(p + 0x08);
                    bmd->mdl3.mtxRegOffset = gcesfa::utils::ReadBE32(p + 0x0C);
                    bmd->mdl3.reservedOffset1 = gcesfa::utils::ReadBE32(p + 0x10);
                    bmd->mdl3.reservedOffset2 = gcesfa::utils::ReadBE32(p + 0x14);
                    bmd->mdl3.nameTableOffset = gcesfa::utils::ReadBE32(p + 0x18);
                }
                break;
            default:
                break;
            }

            gcesfa::formats::SwapJ3DBlockInPlace(block.tag, block.data.data(), payloadSize);
        }

        bmd->blocks.push_back(std::move(block));
        currentOffset += block.size;
    }

    return bmd;
}

void ExportBmd(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto bmd = std::static_pointer_cast<gcesfa::formats::BmdFile>(asset);

    // 1. Compute aligned block sizes
    uint32_t totalFileSize = 32;
    std::vector<uint32_t> alignedBlockSizes;
    alignedBlockSizes.reserve(bmd->blocks.size());

    for (const auto& block : bmd->blocks) {
        uint32_t blockSize = 8 + static_cast<uint32_t>(block.data.size());
        if (blockSize % 32 != 0) {
            blockSize += (32 - (blockSize % 32));
        }
        alignedBlockSizes.push_back(blockSize);
        totalFileSize += blockSize;
    }

    // 2. Write File Header (32 bytes)
    gcesfa::utils::WriteFourCC(writer, bmd->header.magic1);
    gcesfa::utils::WriteFourCC(writer, bmd->header.magic2);
    writer.Write(totalFileSize);
    writer.Write(static_cast<uint32_t>(bmd->blocks.size()));
    for (size_t i = 0; i < 16; ++i) {
        writer.Write(bmd->header.svnRevision[i]);
    }

    // 3. Write Blocks
    for (size_t i = 0; i < bmd->blocks.size(); ++i) {
        const auto& block = bmd->blocks[i];
        uint32_t alignedSize = alignedBlockSizes[i];

        gcesfa::utils::WriteFourCC(writer, block.tag);
        writer.Write(alignedSize);

        if (!block.data.empty()) {
            writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(block.data.data())), block.data.size());
        }

        uint32_t written = 8 + static_cast<uint32_t>(block.data.size());
        if (alignedSize > written) {
            std::vector<char> pad(alignedSize - written, 0);
            writer.Write(pad.data(), pad.size());
        }
    }
}

class RawBmtFile : public esfa::interface::ParsedAsset {
public:
    std::vector<uint8_t> data;
};

std::shared_ptr<esfa::interface::ParsedAsset> ParseBmt(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& ctx)
{
    uint8_t magic[4] = {};
    if (meta.size >= sizeof(magic)) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(magic), sizeof(magic));
    }

    // The bmt extension is shared with the RhythmLib melody table, which has
    // no magic. Only the J3D material table is a J3D2 container.
    if (gcesfa::utils::HasMagic(magic, sizeof(magic), "J3D2", 4)) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        return ParseBmd(reader, meta, ctx);
    }

    auto raw = std::make_shared<RawBmtFile>();
    raw->data.resize(meta.size);
    if (meta.size > 0) {
        reader.Seek(0, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(raw->data.data()), static_cast<int32_t>(meta.size));
    }
    gcesfa::formats::SwapBmtInPlace(raw->data.data(), raw->data.size());
    return raw;
}

void ExportBmt(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& ctx)
{
    if (auto raw = std::dynamic_pointer_cast<RawBmtFile>(asset)) {
        gcesfa::utils::WriteBytes(writer, raw->data.data(), raw->data.size());
        return;
    }
    ExportBmd(writer, asset, ctx);
}

} // namespace

namespace gcesfa::formats {

void RegisterBmd(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bmd", ParseBmd);
    registry.RegisterWriter("bmd", ExportBmd);
    registry.RegisterReader("bdl", ParseBmd);
    registry.RegisterWriter("bdl", ExportBmd);
    registry.RegisterReader("bmd3", ParseBmd);
    registry.RegisterWriter("bmd3", ExportBmd);
    registry.RegisterReader("bmd2", ParseBmd);
    registry.RegisterWriter("bmd2", ExportBmd);
    registry.RegisterReader("bdl4", ParseBmd);
    registry.RegisterWriter("bdl4", ExportBmd);
    registry.RegisterReader("bdl3", ParseBmd);
    registry.RegisterWriter("bdl3", ExportBmd);
    registry.RegisterReader("bmt", ParseBmt);
    registry.RegisterWriter("bmt", ExportBmt);
}

} // namespace gcesfa::formats
