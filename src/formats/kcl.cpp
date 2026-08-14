/**
 * @file kcl.cpp
 *
 * Parser and exporter for Nintendo KCL 3D spatial collision mesh format.
 *
 * References:
 *  - Nintendo standard KCL collision specification
 */

#include "gcesfa/formats/kcl.hpp"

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
    while (currentPos % alignment != 0) {
        writer.Write(static_cast<uint8_t>(0));
        currentPos++;
    }
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseKcl(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto kcl = std::make_shared<gcesfa::formats::KclFile>();

    // 1. Read Header (64 bytes)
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
    kcl->header.padding[0] = reader.ReadUInt32();
    kcl->header.padding[1] = reader.ReadUInt32();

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
    if (kcl->header.nrmDataOffset < meta.size && kcl->header.prismDataOffset > kcl->header.nrmDataOffset) {
        uint32_t nrmCount = (kcl->header.prismDataOffset - kcl->header.nrmDataOffset) / 12;
        reader.Seek(kcl->header.nrmDataOffset, esfa::stream::SeekOffsetType::Start);
        kcl->normals.resize(nrmCount);
        for (uint32_t i = 0; i < nrmCount; ++i) {
            kcl->normals[i].x = reader.ReadSingle();
            kcl->normals[i].y = reader.ReadSingle();
            kcl->normals[i].z = reader.ReadSingle();
        }
    }

    // 4. Read Prisms
    if (kcl->header.prismDataOffset < meta.size && kcl->header.blockDataOffset > kcl->header.prismDataOffset) {
        uint32_t prismCount = (kcl->header.blockDataOffset - kcl->header.prismDataOffset) / 16;
        reader.Seek(kcl->header.prismDataOffset, esfa::stream::SeekOffsetType::Start);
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
    }

    return kcl;
}

void ExportKcl(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto kcl = std::static_pointer_cast<gcesfa::formats::KclFile>(asset);

    uint32_t currentPos = 64; // Header size
    AlignWriter(writer, 4, currentPos);

    uint32_t posDataOffset = currentPos;
    currentPos += static_cast<uint32_t>(kcl->positions.size() * 12);
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t nrmDataOffset = currentPos;
    currentPos += static_cast<uint32_t>(kcl->normals.size() * 12);
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t prismDataOffset = currentPos;
    currentPos += static_cast<uint32_t>(kcl->prisms.size() * 16);
    if (currentPos % 4 != 0) currentPos += (4 - (currentPos % 4));

    uint32_t blockDataOffset = currentPos;

    // 1. Write Header (64 bytes)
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
    writer.Write(kcl->header.padding[0]);
    writer.Write(kcl->header.padding[1]);

    uint32_t written = 64;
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
