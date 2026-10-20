#include "gcesfa/formats/wiiu/gmx.hpp"
#include "gcesfa/utils/writer_utils.hpp"

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/stream.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {

static inline float ReadBEFloat(const uint8_t* p) {
    const uint32_t v = gcesfa::utils::ReadBE32(p);
    float f;
    std::memcpy(&f, &v, sizeof(f));
    return f;
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseGmx(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    esfa::interface::AssetContext&)
{
    if (meta.size < 16) {
        throw std::runtime_error("ParseGmx: file too small");
    }

    auto gmx = std::make_shared<gcesfa::formats::GmxFile>();

    gmx->magic = reader.ReadUInt32();
    if (gmx->magic != 0x474D5832) { // 'GMX2'
        throw std::runtime_error("ParseGmx: magic must be 'GMX2'");
    }
    gmx->headerSize = reader.ReadUInt32();

    gcesfa::formats::GmxSubmesh* currentMesh = nullptr;
    uint32_t currentOffset = 8;

    while (currentOffset + 8 <= meta.size) {
        gcesfa::formats::GmxBlock block;
        block.tag = reader.ReadUInt32();
        block.size = reader.ReadUInt32();

        if (block.size < 8) break;

        const uint32_t payloadSize = block.size - 8;
        block.data.resize(payloadSize);
        if (payloadSize > 0) {
            reader.Read(reinterpret_cast<char*>(block.data.data()), static_cast<int32_t>(payloadSize));
        }

        if (block.tag == 0x4D455348) { // 'MESH'
            if (payloadSize >= 16) {
                gmx->meshes.emplace_back();
                currentMesh = &gmx->meshes.back();

                const uint8_t* p = block.data.data();
                const uint32_t w3 = gcesfa::utils::ReadBE32(p + 4);
                currentMesh->stride = w3 >> 16;
                currentMesh->vertCount = w3 & 0xFFFF;
                currentMesh->indexCount = (payloadSize >= 20)
                    ? gcesfa::utils::ReadBE32(p + 12)
                    : 0;
            }
        } else if (block.tag == 0x56455254 && currentMesh != nullptr) { // 'VERT'
            const uint32_t stride = currentMesh->stride;
            const uint32_t count = currentMesh->vertCount;
            if (stride >= 32 && count * stride <= payloadSize) {
                currentMesh->vertices.resize(count);
                for (uint32_t i = 0; i < count; i++) {
                    const uint8_t* vp = block.data.data() + i * stride;
                    gcesfa::formats::GmxVertex& v = currentMesh->vertices[i];
                    v.pos[0] = ReadBEFloat(vp + 0);
                    v.pos[1] = ReadBEFloat(vp + 4);
                    v.pos[2] = ReadBEFloat(vp + 8);
                    v.norm[0] = ReadBEFloat(vp + 12);
                    v.norm[1] = ReadBEFloat(vp + 16);
                    v.norm[2] = ReadBEFloat(vp + 20);
                    if (stride >= 36) {
                        std::memcpy(v.color, vp + 24, 4);
                        v.uv[0] = ReadBEFloat(vp + 28);
                        v.uv[1] = ReadBEFloat(vp + 32);
                    } else {
                        v.color[0] = v.color[1] = v.color[2] = v.color[3] = 255;
                        v.uv[0] = ReadBEFloat(vp + 24);
                        v.uv[1] = ReadBEFloat(vp + 28);
                    }
                }
            }
        } else if (block.tag == 0x494E4458 && currentMesh != nullptr) { // 'INDX'
            const uint32_t count = currentMesh->indexCount;
            if (count * 2 <= payloadSize) {
                currentMesh->indices.resize(count);
                for (uint32_t i = 0; i < count; i++) {
                    currentMesh->indices[i] = gcesfa::utils::ReadBE16(block.data.data() + i * 2);
                }
            }
        } else if (block.tag == 0x454E4458) { // 'ENDX'
            gmx->blocks.push_back(std::move(block));
            break;
        }

        currentOffset += block.size;
        gmx->blocks.push_back(std::move(block));
    }

    return gmx;
}

void WriteGmx(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    esfa::interface::AssetContext&)
{
    auto gmx = std::static_pointer_cast<gcesfa::formats::GmxFile>(asset);

    writer.Write(gmx->magic);
    writer.Write(gmx->headerSize);

    size_t meshIdx = 0;
    for (const auto& block : gmx->blocks) {
        writer.Write(block.tag);
        writer.Write(block.size);

        if (block.tag == 0x4D455348) { // 'MESH'
            if (meshIdx < gmx->meshes.size() && block.data.size() >= 16) {
                std::vector<uint8_t> payload = block.data;
                const auto& m = gmx->meshes[meshIdx];
                const uint32_t w3 = (m.stride << 16) | (m.vertCount & 0xFFFF);
                writer.Write(reinterpret_cast<const uint32_t*>(payload.data())[0]);
                writer.Write(w3);
                writer.Write(reinterpret_cast<const uint32_t*>(payload.data())[2]);
                writer.Write(m.indexCount);
                if (payload.size() > 16) {
                    gcesfa::utils::WriteBytes(writer, payload.data() + 16, payload.size() - 16);
                }
            } else {
                gcesfa::utils::WriteBytes(writer, block.data.data(), block.data.size());
            }
        } else if (block.tag == 0x56455254) { // 'VERT'
            if (meshIdx < gmx->meshes.size() && !gmx->meshes[meshIdx].vertices.empty()) {
                const auto& m = gmx->meshes[meshIdx];
                for (const auto& v : m.vertices) {
                    writer.Write(v.pos[0]);
                    writer.Write(v.pos[1]);
                    writer.Write(v.pos[2]);
                    writer.Write(v.norm[0]);
                    writer.Write(v.norm[1]);
                    writer.Write(v.norm[2]);
                    if (m.stride >= 36) {
                        writer.Write(v.color[0]);
                        writer.Write(v.color[1]);
                        writer.Write(v.color[2]);
                        writer.Write(v.color[3]);
                        writer.Write(v.uv[0]);
                        writer.Write(v.uv[1]);
                    } else {
                        writer.Write(v.uv[0]);
                        writer.Write(v.uv[1]);
                    }
                }
            } else {
                gcesfa::utils::WriteBytes(writer, block.data.data(), block.data.size());
            }
        } else if (block.tag == 0x494E4458) { // 'INDX'
            if (meshIdx < gmx->meshes.size() && !gmx->meshes[meshIdx].indices.empty()) {
                const auto& m = gmx->meshes[meshIdx];
                for (uint16_t idx : m.indices) {
                    writer.Write(idx);
                }
                const size_t written = m.indices.size() * sizeof(uint16_t);
                if (block.data.size() > written) {
                    gcesfa::utils::WriteBytes(writer, block.data.data() + written, block.data.size() - written);
                }
                meshIdx++;
            } else {
                gcesfa::utils::WriteBytes(writer, block.data.data(), block.data.size());
            }
        } else if (block.tag == 0x564D4150) { // 'VMAP'
            const size_t count = block.data.size() / sizeof(uint32_t);
            const uint32_t* words = reinterpret_cast<const uint32_t*>(block.data.data());
            for (size_t wi = 0; wi < count; wi++) {
                writer.Write(gcesfa::utils::ReadBE32(reinterpret_cast<const uint8_t*>(&words[wi])));
            }
            const size_t rem = block.data.size() % sizeof(uint32_t);
            if (rem > 0) {
                gcesfa::utils::WriteBytes(writer, block.data.data() + count * sizeof(uint32_t), rem);
            }
        } else {
            gcesfa::utils::WriteBytes(writer, block.data.data(), block.data.size());
        }
    }
}

} // namespace

namespace gcesfa::formats {
void RegisterGmx(esfa::interface::Registry& registry) {
    registry.RegisterReader("gmx", ParseGmx);
    registry.RegisterWriter("gmx", WriteGmx);
}
} // namespace gcesfa::formats
