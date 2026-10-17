#include "gcesfa/formats/archives/gfx2.hpp"
#include "esfa/processing/bit/converter.hpp"
#include "gcesfa/logger.hpp"
#include "gcesfa/utils/writer_utils.hpp"
#include "gcesfa/utils/error_utils.hpp"
#include "gcesfa/utils/mmap.hpp"
#include "gcesfa/context.hpp"
#include "gcesfa/logger.hpp"
#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "esfa/processing/stream/memory_view_stream.hpp"
#include <cstdint>

namespace {
using gcesfa::formats::Gfx2BlockTypes;
using gcesfa::formats::GX2Texture;
bool MagicCheck(esfa::binary::Reader& reader, uint32_t* out) {
    reader.Read(reinterpret_cast<char*>(out), 4);
    char* magick = reinterpret_cast<char*>(out);
    printf("Magick 0x%X 0x%X 0x%X 0x%X\n", magick[0], magick[1], magick[2], magick[3]);
    return magick[0] == 'B' && magick[1] == 'L' && magick[2] == 'K' && magick[3] == '{';
}

bool MiscBlockCheck(Gfx2BlockTypes block_type) {
    return block_type == Gfx2BlockTypes::END_OF_FILE || 
    block_type == Gfx2BlockTypes::PADDING ||
    block_type == Gfx2BlockTypes::TEXTURE_IMAGE_DATA ||
    block_type == Gfx2BlockTypes::TEXTURE_MIPMAP_DATA;
}

std::shared_ptr<esfa::interface::ParsedAsset> 
    ParseGfx2(
        esfa::binary::Reader& reader, 
        const esfa::interface::AssetMeta&, 
        esfa::interface::AssetContext&
) {
    auto gfx2 = std::make_shared<gcesfa::formats::Gfx2File>();
    reader.Read(reinterpret_cast<char*>(&gfx2->header.magick), 4);
    gfx2->header.header_size = reader.ReadUInt32();
    gfx2->header.major_version = reader.ReadUInt32();
    gfx2->header.minor_version = reader.ReadUInt32();
    gfx2->header.gpu_version = reader.ReadUInt32();
    gfx2->header.alignment_mode = reader.ReadUInt32();
    gfx2->header.padding = reader.ReadUInt64();

    uint32_t blkMagic;
    while((MagicCheck(reader, &blkMagic)))
    {
        gcesfa::formats::Gfx2Block block;
        block.magick = blkMagic;
        block.header_size = reader.ReadUInt32();
        block.major_version = reader.ReadUInt32();
        block.minor_version = reader.ReadUInt32();
        block.block_type = static_cast<Gfx2BlockTypes>(reader.ReadUInt32());
        block.data_size = reader.ReadUInt32();
        block.padding = reader.ReadUInt64();
        if(MiscBlockCheck(block.block_type)) {
            std::vector<uint8_t> vec(block.data_size);
            reader.Read(reinterpret_cast<char*>(vec.data()), static_cast<int32_t>(vec.size()));
            block.data = vec;
            if(block.data_size == 0 && block.block_type == gcesfa::formats::Gfx2BlockTypes::END_OF_FILE) {
                 gfx2->blocks.push_back(block);  
                break;
            }
        } else if(block.block_type == Gfx2BlockTypes::TEXTURE_HEADER) {
            GX2Texture tex;
            tex.surface.dimension = static_cast<gcesfa::formats::GX2SurfaceDim>(reader.ReadUInt32());
            tex.surface.width = reader.ReadUInt32();
            tex.surface.height = reader.ReadUInt32();
            tex.surface.depth = reader.ReadUInt32();
            tex.surface.mip_levels = reader.ReadUInt32();
            tex.surface.format = static_cast<gcesfa::formats::GX2SurfaceFormat>(reader.ReadUInt32());
            tex.surface.aa_mode = static_cast<gcesfa::formats::GX2AAMode>(reader.ReadUInt32());
            tex.surface.surface_use = static_cast<gcesfa::formats::GX2SurfaceUse>(reader.ReadUInt32());
            tex.surface.image_size = reader.ReadUInt32();
            tex.surface.image_data_ptr = reader.ReadUInt32();
            tex.surface.mipmap_size = reader.ReadUInt32();
            tex.surface.mipmap_data_ptr = reader.ReadUInt32();
            tex.surface.tile_mode = static_cast<gcesfa::formats::GX2TileMode>(reader.ReadUInt32());
            tex.surface.swizzle_value = reader.ReadUInt32();
            tex.surface.alignment = reader.ReadUInt32();
            tex.surface.pitch = reader.ReadUInt32();
            tex.surface.mip_level_offsets.resize(13);
            for(auto& mip_off : tex.surface.mip_level_offsets) {
                mip_off = reader.ReadUInt32();
            }
            tex.view_first_mip = reader.ReadUInt32();
            tex.view_num_mips = reader.ReadUInt32();
            tex.view_first_slice = reader.ReadUInt32();
            tex.view_num_slices = reader.ReadUInt32();
            tex.comp_map = reader.ReadUInt32();
            for(int regI = 0; regI < 5; regI++) {
                tex.registers[regI] = reader.ReadUInt32();
            }
            block.data = tex;
        }
        gfx2->blocks.push_back(block);  
    }
    
    return gfx2;
}

void WriteGfx2(
        esfa::binary::Writer& writer, 
        std::shared_ptr<esfa::interface::ParsedAsset> asset, 
        esfa::interface::AssetContext&
    ) {
    auto gfx2 = std::static_pointer_cast<gcesfa::formats::Gfx2File>(asset);

    writer.Write(gfx2->header.magick);
    writer.Write(gfx2->header.header_size);
    writer.Write(gfx2->header.major_version);
    writer.Write(gfx2->header.minor_version);
    writer.Write(gfx2->header.gpu_version);
    writer.Write(gfx2->header.alignment_mode);
    writer.Write(gfx2->header.padding);
    
    for(auto& block : gfx2->blocks)
    {
        writer.Write(block.magick);
        writer.Write(block.header_size);
        writer.Write(block.major_version);
        writer.Write(block.minor_version);
        writer.Write(static_cast<uint32_t>(block.block_type));
        writer.Write(block.data_size);
        writer.Write(block.padding);
        if(MiscBlockCheck(block.block_type)) {
            std::vector<uint8_t> vec = std::get<std::vector<uint8_t>>(block.data);;
            writer.Write(reinterpret_cast<char*>(vec.data()), vec.size());
        } else if(block.block_type == Gfx2BlockTypes::TEXTURE_HEADER) {
            GX2Texture tex = std::get<GX2Texture>(block.data);
            writer.Write(static_cast<uint32_t>(tex.surface.dimension));
            writer.Write(tex.surface.width);
            writer.Write(tex.surface.height);
            writer.Write(tex.surface.depth);
            writer.Write(tex.surface.mip_levels);
            writer.Write(static_cast<uint32_t>(tex.surface.format));
            writer.Write(static_cast<uint32_t>(tex.surface.aa_mode));
            writer.Write(static_cast<uint32_t>(tex.surface.surface_use));
            writer.Write(tex.surface.image_size);
            writer.Write(tex.surface.image_data_ptr);
            writer.Write(tex.surface.mipmap_size);
            writer.Write(tex.surface.mipmap_data_ptr);
            writer.Write(static_cast<uint32_t>(tex.surface.tile_mode));
            writer.Write(tex.surface.swizzle_value);
            writer.Write(tex.surface.alignment);
            writer.Write(tex.surface.pitch);
            for(auto& mip_off : tex.surface.mip_level_offsets) {
                writer.Write(mip_off);
            }
            writer.Write(tex.view_first_mip);
            writer.Write(tex.view_num_mips);
            writer.Write(tex.view_first_slice);
            writer.Write(tex.view_num_slices);
            writer.Write(tex.comp_map);
            for(int regI = 0; regI < 5; regI++) {
                writer.Write(tex.registers[regI]);
            }
        }
    }
    

}

}

void gcesfa::formats::RegisterGfx2(esfa::interface::Registry& registry) {
    registry.RegisterReader("gtx", ParseGfx2);
    registry.RegisterWriter("gtx", WriteGfx2);
}
