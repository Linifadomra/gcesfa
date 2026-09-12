/**
 * @file dzb.cpp
 *
 * Parser and exporter for Nintendo DZB 3D octree collision mesh format.
 *
 * References:
 *  - https://wiki.cloudmodding.com/tww/DZB
 *  - JSystem / Twilight Princess collision engine (d_bg_w.h, cBgD_t)
 */

#include "gcesfa/formats/scene/dzb.hpp"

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

namespace {

void AlignWriter(esfa::binary::Writer& writer, uint32_t alignment, uint32_t& currentPos)
{
    uint32_t pad = (alignment - (currentPos % alignment)) % alignment;
    if (pad > 0) {
        char zero[32] = {0};
        writer.Write(zero, pad);
        currentPos += pad;
    }
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseDzb(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 52) {
        throw std::runtime_error("ParseDzb: file size too small for 52-byte header");
    }

    auto dzb = std::make_shared<gcesfa::formats::DzbFile>();

    // 1. Read Header (52 bytes)
    dzb->header.vtxCount = reader.ReadUInt32();
    dzb->header.vtxOffset = reader.ReadUInt32();
    dzb->header.triCount = reader.ReadUInt32();
    dzb->header.triOffset = reader.ReadUInt32();
    dzb->header.blkCount = reader.ReadUInt32();
    dzb->header.blkOffset = reader.ReadUInt32();
    dzb->header.treeCount = reader.ReadUInt32();
    dzb->header.treeOffset = reader.ReadUInt32();
    dzb->header.grpCount = reader.ReadUInt32();
    dzb->header.grpOffset = reader.ReadUInt32();
    dzb->header.propCount = reader.ReadUInt32();
    dzb->header.propOffset = reader.ReadUInt32();
    dzb->header.padding = reader.ReadUInt32();

    // 2. Read Vertices
    if (dzb->header.vtxCount > 0 && dzb->header.vtxOffset < meta.size) {
        reader.Seek(dzb->header.vtxOffset, esfa::stream::SeekOffsetType::Start);
        dzb->vertices.resize(dzb->header.vtxCount);
        for (uint32_t i = 0; i < dzb->header.vtxCount; ++i) {
            dzb->vertices[i].x = reader.ReadSingle();
            dzb->vertices[i].y = reader.ReadSingle();
            dzb->vertices[i].z = reader.ReadSingle();
        }
    }

    // 3. Read Triangles
    if (dzb->header.triCount > 0 && dzb->header.triOffset < meta.size) {
        reader.Seek(dzb->header.triOffset, esfa::stream::SeekOffsetType::Start);
        dzb->triangles.resize(dzb->header.triCount);
        for (uint32_t i = 0; i < dzb->header.triCount; ++i) {
            dzb->triangles[i].vtx0 = reader.ReadUInt16();
            dzb->triangles[i].vtx1 = reader.ReadUInt16();
            dzb->triangles[i].vtx2 = reader.ReadUInt16();
            dzb->triangles[i].propId = reader.ReadUInt16();
            dzb->triangles[i].grpId = reader.ReadUInt16();
        }
    }

    // 4. Read Blocks
    if (dzb->header.blkCount > 0 && dzb->header.blkOffset < meta.size) {
        reader.Seek(dzb->header.blkOffset, esfa::stream::SeekOffsetType::Start);
        dzb->blocks.resize(dzb->header.blkCount);
        for (uint32_t i = 0; i < dzb->header.blkCount; ++i) {
            dzb->blocks[i].startTriIndex = reader.ReadUInt16();
        }
    }

    // 5. Read Octree Nodes
    if (dzb->header.treeCount > 0 && dzb->header.treeOffset < meta.size) {
        reader.Seek(dzb->header.treeOffset, esfa::stream::SeekOffsetType::Start);
        dzb->treeNodes.resize(dzb->header.treeCount);
        for (uint32_t i = 0; i < dzb->header.treeCount; ++i) {
            dzb->treeNodes[i].flag = reader.ReadUInt16();
            dzb->treeNodes[i].parentId = reader.ReadUInt16();
            for (size_t k = 0; k < 8; ++k) {
                dzb->treeNodes[i].id[k] = reader.ReadUInt16();
            }
        }
    }

    // 6. Read Groups
    if (dzb->header.grpCount > 0 && dzb->header.grpOffset < meta.size) {
        reader.Seek(dzb->header.grpOffset, esfa::stream::SeekOffsetType::Start);
        dzb->groups.resize(dzb->header.grpCount);
        for (uint32_t i = 0; i < dzb->header.grpCount; ++i) {
            dzb->groups[i].nameOffset = reader.ReadUInt32();
            dzb->groups[i].scale.x = reader.ReadSingle();
            dzb->groups[i].scale.y = reader.ReadSingle();
            dzb->groups[i].scale.z = reader.ReadSingle();
            dzb->groups[i].rotation.x = reader.ReadInt16();
            dzb->groups[i].rotation.y = reader.ReadInt16();
            dzb->groups[i].rotation.z = reader.ReadInt16();
            dzb->groups[i].pad = reader.ReadUInt16();
            dzb->groups[i].translation.x = reader.ReadSingle();
            dzb->groups[i].translation.y = reader.ReadSingle();
            dzb->groups[i].translation.z = reader.ReadSingle();
            dzb->groups[i].parent = reader.ReadUInt16();
            dzb->groups[i].nextSibling = reader.ReadUInt16();
            dzb->groups[i].firstChild = reader.ReadUInt16();
            dzb->groups[i].roomId = reader.ReadUInt16();
            dzb->groups[i].firstVtxIdx = reader.ReadUInt16();
            dzb->groups[i].treeIdx = reader.ReadUInt16();
            dzb->groups[i].info = reader.ReadUInt32();
        }
    }

    // 7. Read Properties
    if (dzb->header.propCount > 0 && dzb->header.propOffset < meta.size) {
        reader.Seek(dzb->header.propOffset, esfa::stream::SeekOffsetType::Start);
        dzb->properties.resize(dzb->header.propCount);
        for (uint32_t i = 0; i < dzb->header.propCount; ++i) {
            dzb->properties[i].info0 = reader.ReadUInt32();
            dzb->properties[i].info1 = reader.ReadUInt32();
            dzb->properties[i].info2 = reader.ReadUInt32();
            dzb->properties[i].passFlag = reader.ReadUInt32();
        }
    }

    // 8. Read trailing string pool or extra data
    uint32_t maxReadOffset = std::max({
        dzb->header.vtxOffset + dzb->header.vtxCount * 12,
        dzb->header.triOffset + dzb->header.triCount * 10,
        dzb->header.blkOffset + dzb->header.blkCount * 2,
        dzb->header.treeOffset + dzb->header.treeCount * 20,
        dzb->header.grpOffset + dzb->header.grpCount * 52,
        dzb->header.propOffset + dzb->header.propCount * 16,
        52u
    });

    if (meta.size > maxReadOffset) {
        uint32_t poolSize = meta.size - maxReadOffset;
        dzb->stringPool.resize(poolSize);
        reader.Seek(maxReadOffset, esfa::stream::SeekOffsetType::Start);
        reader.Read(reinterpret_cast<char*>(dzb->stringPool.data()), static_cast<int32_t>(poolSize));
    }

    return dzb;
}

void ExportDzb(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto dzb = std::static_pointer_cast<gcesfa::formats::DzbFile>(asset);

    uint32_t currentPos = 52; // Header size
    AlignWriter(writer, 4, currentPos);

    uint32_t vtxOffset = (!dzb->vertices.empty()) ? currentPos : 0;
    currentPos += static_cast<uint32_t>(dzb->vertices.size() * 12);
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t triOffset = (!dzb->triangles.empty()) ? currentPos : 0;
    currentPos += static_cast<uint32_t>(dzb->triangles.size() * 10);
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t blkOffset = (!dzb->blocks.empty()) ? currentPos : 0;
    currentPos += static_cast<uint32_t>(dzb->blocks.size() * 2);
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t treeOffset = (!dzb->treeNodes.empty()) ? currentPos : 0;
    currentPos += static_cast<uint32_t>(dzb->treeNodes.size() * 20);
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t grpOffset = (!dzb->groups.empty()) ? currentPos : 0;
    currentPos += static_cast<uint32_t>(dzb->groups.size() * 52);
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t propOffset = (!dzb->properties.empty()) ? currentPos : 0;
    currentPos += static_cast<uint32_t>(dzb->properties.size() * 16);
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    // 1. Write Header (52 bytes)
    writer.Write(static_cast<uint32_t>(dzb->vertices.size()));
    writer.Write(vtxOffset);
    writer.Write(static_cast<uint32_t>(dzb->triangles.size()));
    writer.Write(triOffset);
    writer.Write(static_cast<uint32_t>(dzb->blocks.size()));
    writer.Write(blkOffset);
    writer.Write(static_cast<uint32_t>(dzb->treeNodes.size()));
    writer.Write(treeOffset);
    writer.Write(static_cast<uint32_t>(dzb->groups.size()));
    writer.Write(grpOffset);
    writer.Write(static_cast<uint32_t>(dzb->properties.size()));
    writer.Write(propOffset);
    writer.Write(dzb->header.padding);

    uint32_t written = 52;
    AlignWriter(writer, 4, written);

    // 2. Write Vertices
    for (const auto& v : dzb->vertices) {
        writer.Write(v.x);
        writer.Write(v.y);
        writer.Write(v.z);
        written += 12;
    }
    AlignWriter(writer, 4, written);

    // 3. Write Triangles
    for (const auto& t : dzb->triangles) {
        writer.Write(t.vtx0);
        writer.Write(t.vtx1);
        writer.Write(t.vtx2);
        writer.Write(t.propId);
        writer.Write(t.grpId);
        written += 10;
    }
    AlignWriter(writer, 4, written);

    // 4. Write Blocks
    for (const auto& b : dzb->blocks) {
        writer.Write(b.startTriIndex);
        written += 2;
    }
    AlignWriter(writer, 4, written);

    // 5. Write Tree Nodes
    for (const auto& node : dzb->treeNodes) {
        writer.Write(node.flag);
        writer.Write(node.parentId);
        for (size_t k = 0; k < 8; ++k) {
            writer.Write(node.id[k]);
        }
        written += 20;
    }
    AlignWriter(writer, 4, written);

    // 6. Write Groups
    for (const auto& g : dzb->groups) {
        writer.Write(g.nameOffset);
        writer.Write(g.scale.x);
        writer.Write(g.scale.y);
        writer.Write(g.scale.z);
        writer.Write(g.rotation.x);
        writer.Write(g.rotation.y);
        writer.Write(g.rotation.z);
        writer.Write(g.pad);
        writer.Write(g.translation.x);
        writer.Write(g.translation.y);
        writer.Write(g.translation.z);
        writer.Write(g.parent);
        writer.Write(g.nextSibling);
        writer.Write(g.firstChild);
        writer.Write(g.roomId);
        writer.Write(g.firstVtxIdx);
        writer.Write(g.treeIdx);
        writer.Write(g.info);
        written += 52;
    }
    AlignWriter(writer, 4, written);

    // 7. Write Properties
    for (const auto& p : dzb->properties) {
        writer.Write(p.info0);
        writer.Write(p.info1);
        writer.Write(p.info2);
        writer.Write(p.passFlag);
        written += 16;
    }
    AlignWriter(writer, 4, written);

    // 8. Write String Pool
    if (!dzb->stringPool.empty()) {
        writer.Write(reinterpret_cast<char*>(dzb->stringPool.data()), dzb->stringPool.size());
        written += static_cast<uint32_t>(dzb->stringPool.size());
        AlignWriter(writer, 4, written);
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterDzb(esfa::interface::Registry& registry)
{
    registry.RegisterReader("dzb", ParseDzb);
    registry.RegisterWriter("dzb", ExportDzb);
}

} // namespace gcesfa::formats
