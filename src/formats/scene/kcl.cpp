/**
 * @file kcl.cpp
 *
 * Parser and exporter for Nintendo KCL 3D spatial collision mesh format.
 *
 * References:
 *  - Nintendo standard KCL collision specification
 */

#include "gcesfa/formats/scene/kcl.hpp"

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

#include "gcesfa/utils/j3d_anim_swap.hpp"

namespace {

const uint32_t kKclPrismSlotBias = 0x10;

void AlignWriter(esfa::binary::Writer& writer, uint32_t alignment, uint32_t& currentPos)
{
    while (currentPos % alignment != 0) {
        writer.Write(static_cast<uint8_t>(0));
        currentPos++;
    }
}

void SwapSpatialBlocks(std::vector<uint8_t>& blockData, const gcesfa::formats::KclHeader& header)
{
    if (blockData.size() < 4) {
        return;
    }

    uint32_t shift = header.shiftWidth;
    uint32_t effMaskX = (header.maskX > 0x80000000u) ? (~header.maskX) : header.maskX;
    uint32_t effMaskY = (header.maskY > 0x80000000u) ? (~header.maskY) : header.maskY;
    uint32_t effMaskZ = (header.maskZ > 0x80000000u) ? (~header.maskZ) : header.maskZ;

    uint32_t xCount = (effMaskX >> shift);
    uint32_t yCount = (effMaskY >> shift);
    uint32_t zCount = (effMaskZ >> shift);
    uint32_t maxRootOffset = ((zCount << header.shiftXY) | (yCount << header.shiftX) | xCount);
    uint32_t rootTableCount = maxRootOffset + 1;

    size_t dataSize = blockData.size();
    std::vector<bool> visited(dataSize, false);
    std::vector<uint32_t> branchOffsets;
    std::vector<uint32_t> leafOffsets;

    // 1. Process Root Table
    for (uint32_t i = 0; i < rootTableCount; ++i) {
        size_t off = static_cast<size_t>(i) * 4;
        if (off + 4 > dataSize) {
            break;
        }

        uint8_t* p = blockData.data() + off;
        int32_t val = static_cast<int32_t>((static_cast<uint32_t>(p[0]) << 24) |
                                            (static_cast<uint32_t>(p[1]) << 16) |
                                            (static_cast<uint32_t>(p[2]) << 8)  |
                                            static_cast<uint32_t>(p[3]));

        if (val >= 0) {
            branchOffsets.push_back(static_cast<uint32_t>(val));
        } else {
            leafOffsets.push_back(static_cast<uint32_t>(val) & 0x7FFFFFFFu);
        }

        uint32_t leVal = static_cast<uint32_t>(val);
        std::memcpy(p, &leVal, 4);
        visited[off] = true;
        visited[off + 1] = true;
        visited[off + 2] = true;
        visited[off + 3] = true;
    }

    // 2. Process Branch Nodes (each contains 8 child int32 entries)
    while (!branchOffsets.empty()) {
        uint32_t nodeOffset = branchOffsets.back();
        branchOffsets.pop_back();

        if (static_cast<size_t>(nodeOffset) + 32 > dataSize) {
            continue;
        }
        if (visited[nodeOffset]) {
            continue;
        }

        for (uint32_t c = 0; c < 8; ++c) {
            size_t off = static_cast<size_t>(nodeOffset) + static_cast<size_t>(c) * 4;
            uint8_t* p = blockData.data() + off;
            int32_t childVal = static_cast<int32_t>((static_cast<uint32_t>(p[0]) << 24) |
                                                     (static_cast<uint32_t>(p[1]) << 16) |
                                                     (static_cast<uint32_t>(p[2]) << 8)  |
                                                     static_cast<uint32_t>(p[3]));

            if (childVal >= 0) {
                branchOffsets.push_back(nodeOffset + static_cast<uint32_t>(childVal));
            } else {
                leafOffsets.push_back(nodeOffset + (static_cast<uint32_t>(childVal) & 0x7FFFFFFFu));
            }

            uint32_t leChildVal = static_cast<uint32_t>(childVal);
            std::memcpy(p, &leChildVal, 4);
            visited[off] = true;
            visited[off + 1] = true;
            visited[off + 2] = true;
            visited[off + 3] = true;
        }
    }

    // 3. Process Leaf Lists (each is an array of uint16 ending with 0x0000)
    while (!leafOffsets.empty()) {
        uint32_t leafOffset = leafOffsets.back();
        leafOffsets.pop_back();

        size_t curr = leafOffset + 2;
        while (curr + 2 <= dataSize) {
            if (visited[curr]) {
                break;
            }
            uint8_t* p = blockData.data() + curr;
            uint16_t prismIdx = static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | static_cast<uint16_t>(p[1]));

            uint16_t lePrismIdx = prismIdx;
            std::memcpy(p, &lePrismIdx, 2);
            visited[curr] = true;
            visited[curr + 1] = true;
            curr += 2;

            if (prismIdx == 0) {
                break;
            }
        }
    }
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseKcl(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    if (meta.size < 56) {
        throw std::runtime_error("ParseKcl: file size too small for 56-byte header");
    }

    auto kcl = std::make_shared<gcesfa::formats::KclFile>();

    // 1. Read Header (56 bytes)
    kcl->header.posDataOffset = reader.ReadUInt32();
    kcl->header.nrmDataOffset = reader.ReadUInt32();
    kcl->header.prismDataOffset = reader.ReadUInt32();
    kcl->header.blockDataOffset = reader.ReadUInt32();
    kcl->header.prismThickness = reader.ReadSingle();
    kcl->header.minPos.x = reader.ReadSingle();
    kcl->header.minPos.y = reader.ReadSingle();
    kcl->header.minPos.z = reader.ReadSingle();
    kcl->header.maskX = reader.ReadUInt32();
    kcl->header.maskY = reader.ReadUInt32();
    kcl->header.maskZ = reader.ReadUInt32();
    kcl->header.shiftWidth = reader.ReadUInt32();
    kcl->header.shiftX = reader.ReadUInt32();
    kcl->header.shiftXY = reader.ReadUInt32();

    // 2. Read Positions
    if (kcl->header.posDataOffset < meta.size && kcl->header.nrmDataOffset > kcl->header.posDataOffset) {
        uint32_t posCount = (kcl->header.nrmDataOffset - kcl->header.posDataOffset) / 12;
        reader.Seek(kcl->header.posDataOffset, esfa::stream::SeekOffsetType::Start);
        kcl->positions.resize(posCount);
        for (uint32_t i = 0; i < posCount; ++i) {
            kcl->positions[i].x = reader.ReadSingle();
            kcl->positions[i].y = reader.ReadSingle();
            kcl->positions[i].z = reader.ReadSingle();
        }
    }

    // 3. Read Normals
    const uint32_t prismTableStart = kcl->header.prismDataOffset + kKclPrismSlotBias;
    if (kcl->header.nrmDataOffset < meta.size && prismTableStart > kcl->header.nrmDataOffset) {
        uint32_t nrmCount = (prismTableStart - kcl->header.nrmDataOffset) / 12;
        reader.Seek(kcl->header.nrmDataOffset, esfa::stream::SeekOffsetType::Start);
        kcl->normals.resize(nrmCount);
        for (uint32_t i = 0; i < nrmCount; ++i) {
            kcl->normals[i].x = reader.ReadSingle();
            kcl->normals[i].y = reader.ReadSingle();
            kcl->normals[i].z = reader.ReadSingle();
        }
    }

    // 4. Read Prisms
    if (prismTableStart < meta.size && kcl->header.blockDataOffset > prismTableStart) {
        uint32_t prismCount = (kcl->header.blockDataOffset - prismTableStart) / 16;
        reader.Seek(prismTableStart, esfa::stream::SeekOffsetType::Start);
        kcl->prisms.resize(prismCount);
        for (uint32_t i = 0; i < prismCount; ++i) {
            kcl->prisms[i].length = reader.ReadSingle();
            kcl->prisms[i].posIndex = reader.ReadUInt16();
            kcl->prisms[i].dirIndex = reader.ReadUInt16();
            kcl->prisms[i].normalAIndex = reader.ReadUInt16();
            kcl->prisms[i].normalBIndex = reader.ReadUInt16();
            kcl->prisms[i].normalCIndex = reader.ReadUInt16();
            kcl->prisms[i].attribute = reader.ReadUInt16();
        }
    }

    // 5. Read Spatial Blocks
    if (kcl->header.blockDataOffset < meta.size) {
        uint32_t blockDataSize = meta.size - kcl->header.blockDataOffset;
        kcl->spatialBlocks.resize(blockDataSize);
        reader.Seek(kcl->header.blockDataOffset, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(kcl->spatialBlocks.data()), static_cast<int32_t>(blockDataSize));
        SwapSpatialBlocks(kcl->spatialBlocks, kcl->header);
    }

    return kcl;
}

void ExportKcl(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto kcl = std::static_pointer_cast<gcesfa::formats::KclFile>(asset);

    uint32_t currentPos = 56; // Header size
    AlignWriter(writer, 4, currentPos);

    uint32_t posDataOffset = currentPos;
    currentPos += static_cast<uint32_t>(kcl->positions.size() * 12);
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t nrmDataOffset = currentPos;
    currentPos += static_cast<uint32_t>(kcl->normals.size() * 12);
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t prismDataOffset = currentPos - kKclPrismSlotBias;
    currentPos += static_cast<uint32_t>(kcl->prisms.size() * 16);
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t blockDataOffset = currentPos;

    // 1. Write Header (56 bytes)
    writer.Write(posDataOffset);
    writer.Write(nrmDataOffset);
    writer.Write(prismDataOffset);
    writer.Write(blockDataOffset);
    writer.Write(kcl->header.prismThickness);
    writer.Write(kcl->header.minPos.x);
    writer.Write(kcl->header.minPos.y);
    writer.Write(kcl->header.minPos.z);
    writer.Write(kcl->header.maskX);
    writer.Write(kcl->header.maskY);
    writer.Write(kcl->header.maskZ);
    writer.Write(kcl->header.shiftWidth);
    writer.Write(kcl->header.shiftX);
    writer.Write(kcl->header.shiftXY);

    uint32_t written = 56;
    AlignWriter(writer, 4, written);

    // 2. Write Positions
    for (const auto& pos : kcl->positions) {
        writer.Write(pos.x);
        writer.Write(pos.y);
        writer.Write(pos.z);
        written += 12;
    }
    AlignWriter(writer, 4, written);

    // 3. Write Normals
    for (const auto& nrm : kcl->normals) {
        writer.Write(nrm.x);
        writer.Write(nrm.y);
        writer.Write(nrm.z);
        written += 12;
    }
    AlignWriter(writer, 4, written);

    // 4. Write Prisms
    for (const auto& prism : kcl->prisms) {
        writer.Write(prism.length);
        writer.Write(prism.posIndex);
        writer.Write(prism.dirIndex);
        writer.Write(prism.normalAIndex);
        writer.Write(prism.normalBIndex);
        writer.Write(prism.normalCIndex);
        writer.Write(prism.attribute);
        written += 16;
    }
    AlignWriter(writer, 4, written);

    // 5. Write Spatial Blocks
    if (!kcl->spatialBlocks.empty()) {
        for (uint8_t b : kcl->spatialBlocks) {
            writer.Write(b);
            written++;
        }
        AlignWriter(writer, 4, written);
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterKcl(esfa::interface::Registry& registry)
{
    registry.RegisterReader("kcl", ParseKcl);
    registry.RegisterWriter("kcl", ExportKcl);
}

} // namespace gcesfa::formats
