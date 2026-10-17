#include "gcesfa/formats/archives/gfx2.hpp"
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
bool MagicCheck(esfa::binary::Reader& reader) {
    char glorp[4];
    reader.Read(reinterpret_cast<char*>(&glorp), sizeof(glorp));
    printf("RUCK %X%X%X%X\n", glorp[0], glorp[1], glorp[2], glorp[3]);
    return glorp[0] == 'B' && glorp[1] == 'L' && glorp[2] == 'K' && glorp[3] == '{';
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
        const esfa::interface::AssetMeta& meta, 
        esfa::interface::AssetContext& ctx
) {
    printf("READ GFX2\n");
    auto gfx2 = std::make_shared<gcesfa::formats::Gfx2File>();
    gfx2->header.magick = reader.ReadUInt32();
    gfx2->header.header_size = reader.ReadUInt32();
    gfx2->header.major_version = reader.ReadUInt32();
    gfx2->header.minor_version = reader.ReadUInt32();
    gfx2->header.gpu_version = reader.ReadUInt32();
    gfx2->header.alignment_mode = reader.ReadUInt32();
    gfx2->header.padding = reader.ReadUInt64();
    
    gcesfa::formats::Gfx2Block block;
    while((MagicCheck(reader)))
    {
        block.magick = 'BLK{';
        block.header_size = reader.ReadUInt32();
        block.major_version = reader.ReadUInt32();
        block.minor_version = reader.ReadUInt32();
        block.block_type = static_cast<Gfx2BlockTypes>(reader.ReadUInt32());
        printf("BlockType %u\n", block.block_type);
        block.data_size = reader.ReadUInt32();
        if(block.data_size == 0 && block.block_type == gcesfa::formats::Gfx2BlockTypes::END_OF_FILE) break;
        block.padding = reader.ReadUInt64();
        if(MiscBlockCheck(block.block_type)) {
            std::vector<uint8_t> vec(block.data_size);
            reader.Read(reinterpret_cast<char*>(vec.data()), (int32_t)vec.size());
            block.data = vec;
        } else if(block.block_type == Gfx2BlockTypes::TEXTURE_HEADER) {
            GX2Texture tex;
            tex.surface.dimension = (gcesfa::formats::GX2SurfaceDim)reader.ReadUInt32();
            tex.surface.width = reader.ReadUInt32();
            tex.surface.height = reader.ReadUInt32();
            tex.surface.depth = reader.ReadUInt32();
            tex.surface.mip_levels = reader.ReadUInt32();
            tex.surface.format = (gcesfa::formats::GX2SurfaceFormat)reader.ReadUInt32();
            tex.surface.aa_mode = (gcesfa::formats::GX2AAMode)reader.ReadUInt32();
            tex.surface.surface_use = (gcesfa::formats::GX2SurfaceUse)reader.ReadUInt32();
            tex.surface.image_size = reader.ReadUInt32();
            tex.surface.image_data_ptr = reader.ReadUInt32();
            tex.surface.mipmap_size = reader.ReadUInt32();
            tex.surface.mipmap_data_ptr = reader.ReadUInt32();
            tex.surface.tile_mode = (gcesfa::formats::GX2TileMode)reader.ReadUInt32();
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
    printf("WRITE GFX2\n");
    auto archive = std::static_pointer_cast<gcesfa::formats::Gfx2File>(asset);

}

}

void gcesfa::formats::RegisterGfx2(esfa::interface::Registry& registry) {
    registry.RegisterReader("gtx", ParseGfx2);
    registry.RegisterWriter("gtx", WriteGfx2);
}
