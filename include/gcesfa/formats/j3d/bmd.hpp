#pragma once

/**
 * @file bmd.hpp
 *
 * Data model and reader/writer for Nintendo J3D BMD and BDL 3D model formats.
 *
 * @warning The J3D material table shares the bmt extension with the RhythmLib
 * melody table, which has no magic.
 *
 * References:
 *  - https://wiki.cloudmodding.com/zgcn/BMD_and_BDL
 *  - JSystem J3DGraphLoader (J3DModelLoader.h, J3DModelFileData)
 */

#include <array>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// J3D 3D Model File Header (0x20 bytes).
struct BmdFileHeader {
    uint32_t magic1 = 0;                    ///< Magic identifier 'J3D2' (0x4A334432)
    uint32_t magic2 = 0;                    ///< Sub-type identifier 'bmd3', 'bmd2', 'bdl4', or 'bdl3'
    uint32_t fileSize = 0;                  ///< Total file size in bytes
    uint32_t blockNum = 0;                  ///< Number of sections/blocks in file
    std::array<uint8_t, 16> svnRevision{};  ///< SVR revision / alignment padding (16 bytes)
};

// J3D Model Section Block (0x08 bytes header + payload).
struct BmdBlock {
    uint32_t tag = 0;                       ///< FourCC section tag ('INF1', 'VTX1', 'JNT1', 'SHP1', 'MAT3', 'TEX1')
    uint32_t size = 0;                      ///< Block size including 8-byte header (32-byte aligned)
    std::vector<uint8_t> data;              ///< Raw payload excluding 8-byte header
};

// Hierarchy scenegraph node types for INF1.
enum class BmdHierarchyType : uint16_t {
    Finish   = 0x00,                        ///< Ends the hierarchy
    NewNode  = 0x01,                        ///< Creates a child of the previous node
    EndNode  = 0x02,                        ///< Closes the current child node and returns to parent
    Joint    = 0x10,                        ///< Adds a joint to the hierarchy
    Material = 0x11,                        ///< Adds a material to the hierarchy
    Shape    = 0x12                         ///< Adds geometry shape data to the hierarchy
};

// Hierarchy Scenegraph Node (0x04 bytes).
struct BmdHierarchyNode {
    BmdHierarchyType type = BmdHierarchyType::Finish; ///< Node type
    uint16_t data = 0;                                ///< Associated data index (joint, material, or shape index)
};

// Model Hierarchy Information Block (0x18 bytes header).
struct BmdInf1Block {
    uint32_t tag = 0x494E4631;              ///< Magic 'INF1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t flags = 0;                     ///< Hierarchy rendering flags (0: basic, 1: skinning)
    uint16_t padding = 0xFFFF;              ///< Padding bytes (0xFFFF)
    uint32_t packetCount = 0;               ///< Total matrix group count in the file
    uint32_t vertexCount = 0;               ///< Total vertex count across all shapes
    uint32_t hierarchyOffset = 0x18;        ///< Offset to hierarchy scenegraph node stream
};

// GX Vertex Attribute Type for VTX1 and SHP1.
enum class BmdGXAttr : uint32_t {
    PosMtx          = 0x00,                 ///< Position Matrix Index (PNMTXIDX)
    TexMtx0         = 0x01,                 ///< Texture Matrix 0
    TexMtx1         = 0x02,                 ///< Texture Matrix 1
    TexMtx2         = 0x03,                 ///< Texture Matrix 2
    TexMtx3         = 0x04,                 ///< Texture Matrix 3
    TexMtx4         = 0x05,                 ///< Texture Matrix 4
    TexMtx5         = 0x06,                 ///< Texture Matrix 5
    TexMtx6         = 0x07,                 ///< Texture Matrix 6
    TexMtx7         = 0x08,                 ///< Texture Matrix 7
    Position        = 0x09,                 ///< Position of vertex in space
    Normal          = 0x0A,                 ///< Normal for vertex lighting
    Color0          = 0x0B,                 ///< Vertex color slot 0
    Color1          = 0x0C,                 ///< Vertex color slot 1
    Tex0            = 0x0D,                 ///< UV coordinates for texture 0
    Tex1            = 0x0E,                 ///< UV coordinates for texture 1
    Tex2            = 0x0F,                 ///< UV coordinates for texture 2
    Tex3            = 0x10,                 ///< UV coordinates for texture 3
    Tex4            = 0x11,                 ///< UV coordinates for texture 4
    Tex5            = 0x12,                 ///< UV coordinates for texture 5
    Tex6            = 0x13,                 ///< UV coordinates for texture 6
    Tex7            = 0x14,                 ///< UV coordinates for texture 7
    NormalBinormalTangent = 0x19,           ///< NBT tangent space vector triplet
    Null            = 0xFF                  ///< Null attribute (terminates list)
};

// GX Component Data Type.
enum class BmdGXCompType : uint32_t {
    U8    = 0x00,                           ///< Unsigned byte / RGB565
    S8    = 0x01,                           ///< Signed byte / RGB8
    U16   = 0x02,                           ///< Unsigned short / RGBX8
    S16   = 0x03,                           ///< Signed Short / RGBA4
    Float = 0x04,                           ///< Float / RGBA6
    RGBA8 = 0x05                            ///< RGBA8
};

// Vertex Attribute Format Descriptor (0x10 bytes).
struct BmdVertexAttributeFormat {
    BmdGXAttr attr = BmdGXAttr::Null;                    ///< Attribute type
    uint32_t compCount = 0;                              ///< Component count
    BmdGXCompType compType = BmdGXCompType::Float;       ///< Component data type
    uint8_t compShift = 0;                               ///< Shift for fixed-point attribute types
    std::array<uint8_t, 3> padding = {0xFF, 0xFF, 0xFF}; ///< Padding bytes (0xFFFFFF)
};

// Vertex Arrays Header Block (0x40 bytes header).
struct BmdVtx1Block {
    uint32_t tag = 0x56545831;              ///< Magic 'VTX1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint32_t formatTableOffset = 0;         ///< Offset to GX attribute format table
    uint32_t posOffset = 0;                 ///< Offset to vertex position array (Vec3f[])
    uint32_t nrmOffset = 0;                 ///< Offset to vertex normal array (Vec3f[])
    uint32_t nbtOffset = 0;                 ///< Offset to NBT normal/binormal/tangent array
    uint32_t clr0Offset = 0;                ///< Offset to vertex color channel 0 array
    uint32_t clr1Offset = 0;                ///< Offset to vertex color channel 1 array
    uint32_t tex0Offset = 0;                ///< Offset to texture coordinate channel 0 array
    uint32_t tex1Offset = 0;                ///< Offset to texture coordinate channel 1 array
    uint32_t tex2Offset = 0;                ///< Offset to texture coordinate channel 2 array
    uint32_t tex3Offset = 0;                ///< Offset to texture coordinate channel 3 array
    uint32_t tex4Offset = 0;                ///< Offset to texture coordinate channel 4 array
    uint32_t tex5Offset = 0;                ///< Offset to texture coordinate channel 5 array
    uint32_t tex6Offset = 0;                ///< Offset to texture coordinate channel 6 array
    uint32_t tex7Offset = 0;                ///< Offset to texture coordinate channel 7 array
};

// Skinning Envelope Block (0x1C bytes header).
struct BmdEvp1Block {
    uint32_t tag = 0x45565031;              ///< Magic 'EVP1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t envelopeCount = 0;             ///< Number of skinning envelopes
    uint16_t padding = 0;                   ///< Padding bytes
    uint32_t weightCountOffset = 0;         ///< Offset to bone count per envelope array
    uint32_t jointIndexOffset = 0;          ///< Offset to joint index array
    uint32_t weightOffset = 0;              ///< Offset to skin weight float array
    uint32_t invBindMtxOffset = 0;          ///< Offset to inverse bind matrix table
};

// Draw Matrix Table Block (0x14 bytes header).
struct BmdDrw1Block {
    uint32_t tag = 0x44525731;              ///< Magic 'DRW1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t matrixCount = 0;               ///< Total matrix entries
    uint16_t padding = 0;                   ///< Padding bytes
    uint32_t isWeightedOffset = 0;          ///< Offset to weight flag array (0 = single joint, 1 = envelope)
    uint32_t matrixIndexOffset = 0;         ///< Offset to joint or envelope index array
};

// Skeletal Joint Block (0x18 bytes header).
struct BmdJnt1Block {
    uint32_t tag = 0x4A4E5431;              ///< Magic 'JNT1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t jointCount = 0;                ///< Number of joints in skeleton
    uint16_t padding = 0;                   ///< Padding bytes
    uint32_t jointDataOffset = 0;           ///< Offset to joint transform descriptor array (0x40 bytes each)
    uint32_t indexTableOffset = 0;          ///< Offset to joint index remap table
    uint32_t nameTableOffset = 0;           ///< Offset to joint name table
};

// Joint Transform Entry (0x40 bytes).
struct BmdJointData {
    uint16_t kind = 0;                      ///< Joint type / render flags
    uint8_t ignoreParentScale = 0;          ///< Scale inherit flag (SSC: 0: inherit scale, 1: ignore parent scale)
    uint8_t padding = 0;                    ///< Padding byte
    float scaleX = 1.0f;                    ///< Scale X
    float scaleY = 1.0f;                    ///< Scale Y
    float scaleZ = 1.0f;                    ///< Scale Z
    int16_t rotX = 0;                       ///< Rotation X
    int16_t rotY = 0;                       ///< Rotation Y
    int16_t rotZ = 0;                       ///< Rotation Z
    uint16_t rotPadding = 0;                ///< Alignment padding
    float transX = 0.0f;                    ///< Translation X
    float transY = 0.0f;                    ///< Translation Y
    float transZ = 0.0f;                    ///< Translation Z
    float radius = 0.0f;                    ///< Bounding sphere radius
    float bbMinX = 0.0f;                    ///< Bounding box min X
    float bbMinY = 0.0f;                    ///< Bounding box min Y
    float bbMinZ = 0.0f;                    ///< Bounding box min Z
    float bbMaxX = 0.0f;                    ///< Bounding box max X
    float bbMaxY = 0.0f;                    ///< Bounding box max Y
    float bbMaxZ = 0.0f;                    ///< Bounding box max Z
};

// Mesh Shape Geometry Block (0x2C bytes header).
struct BmdShp1Block {
    uint32_t tag = 0x53485031;              ///< Magic 'SHP1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t shapeCount = 0;                ///< Number of mesh shapes
    uint16_t padding = 0;                   ///< Padding bytes
    uint32_t shapeDataOffset = 0;           ///< Offset to shape initialization data array (0x28 bytes each)
    uint32_t indexTableOffset = 0;          ///< Offset to shape index remap table
    uint32_t nameTableOffset = 0;           ///< Offset to shape name table
    uint32_t attribTableOffset = 0;         ///< Offset to vertex attribute descriptor table
    uint32_t mtxTableOffset = 0;            ///< Offset to matrix index table
    uint32_t displayListOffset = 0;         ///< Offset to display list stream
    uint32_t mtxInitDataOffset = 0;         ///< Offset to matrix use data table
    uint32_t packetTableOffset = 0;         ///< Offset to display list packet table
};

// Matrix Evaluation Type for SHP1 Shape Data.
enum class BmdMatrixType : uint8_t {
    SingleMatrix = 0x00,                    ///< Single Matrix
    Billboard    = 0x01,                    ///< Billboard
    YBillboard   = 0x02,                    ///< Y Billboard
    MultiMatrix  = 0x03                     ///< Multi Matrix (Skinned Model)
};

// Primitive Draw Command Type for Display List Data.
enum class BmdPrimitiveType : uint8_t {
    Quads         = 0x80,                   ///< Quads
    Triangles     = 0x90,                   ///< Triangles
    TriangleStrips = 0x98,                  ///< Triangle Strips
    TriangleFans  = 0xA0,                   ///< Triangle Fans
    Lines         = 0xA8,                   ///< Lines
    LineStrips    = 0xB0,                   ///< Line Strips
    Points        = 0xB8                    ///< Points
};

// Shape Initialization Entry (0x28 bytes).
struct BmdShapeInitData {
    BmdMatrixType shapeType = BmdMatrixType::SingleMatrix; ///< Primitive shape type / matrix evaluation mode
    uint8_t padding = 0xFF;                 ///< Padding byte (0xFF)
    uint16_t mtxGroupNum = 0;               ///< Matrix group count
    uint16_t attribOffset = 0;              ///< Offset into vertex attribute descriptor table
    uint16_t firstMtxData = 0;              ///< Index of first MatrixData entry for this shape
    uint16_t firstMtxGroup = 0;             ///< First matrix group index
    uint16_t padding2 = 0xFFFF;             ///< Alignment padding (0xFFFF)
    float radius = 0.0f;                    ///< Bounding sphere radius
    float bbMinX = 0.0f;                    ///< Bounding box min X
    float bbMinY = 0.0f;                    ///< Bounding box min Y
    float bbMinZ = 0.0f;                    ///< Bounding box min Z
    float bbMaxX = 0.0f;                    ///< Bounding box max X
    float bbMaxY = 0.0f;                    ///< Bounding box max Y
    float bbMaxZ = 0.0f;                    ///< Bounding box max Z
};

// Shape Matrix Group Reference Data (0x08 bytes).
struct BmdMatrixData {
    uint16_t useMtxIndex = 0;               ///< Matrix index (if single matrix)
    uint16_t useMtxCount = 0;               ///< Consecutive indices count into MatrixTable
    uint32_t firstUseMtxIndex = 0;          ///< First index in MatrixTable
};

// Shape Primitive Location Data (0x08 bytes).
struct BmdPrimitiveLocation {
    uint32_t size = 0;                      ///< Size in bytes of primitive draw display list
    uint32_t offset = 0;                    ///< Offset relative to SHP1 primitive data start
};

// Shape Vertex Attribute Descriptor (0x08 bytes).
struct BmdShapeAttribute {
    BmdGXAttr attr = BmdGXAttr::Null;            ///< Attribute type
    BmdGXCompType compType = BmdGXCompType::S16; ///< Data type of index into VTX1 banks
};

// Material Entry Descriptor (0x14C bytes).
struct BmdMaterialEntry {
    uint8_t peMode = 1;                                                           ///< Pixel Engine Mode (1: Opaque, 2: Alpha Test, 4: Translucent)
    uint8_t cullModeIdx = 0;                                                      ///< Cull Mode Index
    uint8_t numColorChanIdx = 0;                                                  ///< Num Color Channel Controls Index
    uint8_t numTexGensIdx = 0;                                                    ///< Num Tex Gens Index
    uint8_t numTevStagesIdx = 0;                                                  ///< Num Tev Stages Index
    uint8_t zCompLocIdx = 0;                                                      ///< ZCompLoc Index
    uint8_t zModeIdx = 0;                                                         ///< ZMode Index
    uint8_t ditherIdx = 0;                                                        ///< Dither Index
    std::array<int16_t, 2> matColorIdx = {-1, -1};                                ///< Material Color Indexes
    std::array<int16_t, 4> chanControlIdx = {-1, -1, -1, -1};                     ///< Color Channel Control Indexes
    std::array<int16_t, 2> ambColorIdx = {-1, -1};                                ///< Ambient Color Indexes
    std::array<int16_t, 8> lightIdx = {-1, -1, -1, -1, -1, -1, -1, -1};           ///< Light Color Indexes
    std::array<int16_t, 8> texGenIdx = {-1, -1, -1, -1, -1, -1, -1, -1};          ///< Tex Gen Info Indexes
    std::array<int16_t, 8> postTexGenIdx = {-1, -1, -1, -1, -1, -1, -1, -1};      ///< Post Tex Gen Info Indexes
    std::array<int16_t, 10> texMtxIdx = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1}; ///< Tex Matrix Indexes
    std::array<int16_t, 20> postTexMtxIdx{};                                      ///< Post Tex Matrix Indexes
    std::array<int16_t, 8> texIdx = {-1, -1, -1, -1, -1, -1, -1, -1};             ///< Texture Indexes
    std::array<int16_t, 4> tevKColorIdx = {-1, -1, -1, -1};                       ///< Tev Konst Color Indexes
    std::array<uint8_t, 16> tevKColorSel{};                                       ///< Tev Konst Color Selectors
    std::array<uint8_t, 16> tevKAlphaSel{};                                       ///< Tev Konst Alpha Selectors
    std::array<int16_t, 16> tevOrderIdx{};                                        ///< Tev Order Info Indexes
    std::array<int16_t, 4> tevColorIdx = {-1, -1, -1, -1};                        ///< Tev Color Indexes
    std::array<int16_t, 16> tevStageIdx{};                                        ///< Tev Stage Info Indexes
    std::array<int16_t, 16> tevSwapModeIdx{};                                     ///< Tev Swap Modes Info Indexes
    std::array<int16_t, 16> tevSwapTableIdx{};                                    ///< Tev Swap Mode Tables Indexes
    int16_t fogIdx = -1;                                                          ///< Fog Info Index
    int16_t alphaCompIdx = -1;                                                    ///< Alpha Compare Index
    int16_t blendIdx = -1;                                                        ///< Blend Mode Index
    int16_t nbtScaleIdx = -1;                                                     ///< NBT Scale Index
};

// Material Definition Block (0x84 bytes header).
struct BmdMat3Block {
    uint32_t tag = 0x4D415433;              ///< Magic 'MAT3'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t materialNum = 0;               ///< Number of materials
    uint16_t padding = 0xFFFF;              ///< Padding bytes (0xFFFF)
    uint32_t materialInitDataOffset = 0;    ///< Offset to material initialization descriptors (0x14C bytes each)
    uint32_t materialIdOffset = 0;          ///< Offset to material ID index remap array
    uint32_t nameTableOffset = 0;           ///< Offset to material name table
    uint32_t indInitDataOffset = 0;         ///< Offset to indirect texture setup data
    uint32_t cullModeOffset = 0;            ///< Offset to cull mode array
    uint32_t matColorOffset = 0;            ///< Offset to material color table
    uint32_t colorChanNumOffset = 0;        ///< Offset to color channel count table
    uint32_t colorChanInfoOffset = 0;       ///< Offset to color channel info table
    uint32_t ambColorOffset = 0;            ///< Offset to ambient color table
    uint32_t lightOffset = 0;               ///< Offset to light source table
    uint32_t texGenNumOffset = 0;           ///< Offset to texture generator count table
    uint32_t texCoordInfoOffset = 0;        ///< Offset to texture coordinate info table
    uint32_t texCoord2InfoOffset = 0;       ///< Offset to post-transform texture coordinate table
    uint32_t texMtxInfoOffset = 0;          ///< Offset to texture matrix descriptors
    uint32_t postTexMtxInfoOffset = 0;      ///< Offset to post-texture matrix descriptors 
    uint32_t texNoOffset = 0;               ///< Offset to texture index array referencing TEX1
    uint32_t tevOrderInfoOffset = 0;        ///< Offset to TEV stage order info table (0x04 bytes each)
    uint32_t tevColorOffset = 0;            ///< Offset to TEV register colors
    uint32_t tevKColorOffset = 0;           ///< Offset to TEV constant colors
    uint32_t tevStageNumOffset = 0;         ///< Offset to TEV active stage count table
    uint32_t tevStageInfoOffset = 0;        ///< Offset to TEV stage combiner info table
    uint32_t tevSwapModeInfoOffset = 0;     ///< Offset to TEV swap mode table
    uint32_t tevSwapModeTableOffset = 0;    ///< Offset to TEV swap mode mapping table
    uint32_t fogInfoOffset = 0;             ///< Offset to fog table
    uint32_t alphaCompInfoOffset = 0;       ///< Offset to alpha compare mode table
    uint32_t blendInfoOffset = 0;           ///< Offset to blend mode table
    uint32_t zModeInfoOffset = 0;           ///< Offset to depth test / Z mode table
    uint32_t zCompLocOffset = 0;            ///< Offset to early Z test flag table
    uint32_t ditherInfoOffset = 0;          ///< Offset to dither mode table
    uint32_t nbtScaleOffset = 0;            ///< Offset to NBT normal scaling table
};

// Material Texture Matrix Information (0x64 bytes).
struct BmdTexMtxInfo {
    uint8_t projection = 0;                 ///< Projection type (0: Maya, 1: Standard, Matrix2x4, ...)
    uint8_t padding01 = 0;                  ///< Padding byte
    uint16_t padding02 = 0;                 ///< Padding bytes
    float centerX = 0.0f;                   ///< Rotation center X
    float centerY = 0.0f;                   ///< Rotation center Y
    float centerZ = 0.0f;                   ///< Rotation center Z
    float scaleS = 1.0f;                    ///< Scale S
    float scaleT = 1.0f;                    ///< Scale T
    int16_t rot = 0;                        ///< Rotation
    uint16_t rotPadding = 0;                ///< Alignment padding
    float transS = 0.0f;                    ///< Translation S
    float transT = 0.0f;                    ///< Translation T
    float effectMatrix[16] = {0};           ///< 4x4 effect / projection matrix
};

// MDL3 FIFO Instruction Packet Descriptor (0x08 bytes).
struct BmdMdl3Packet {
    uint32_t offset = 0;                    ///< Relative offset to packet data
    uint32_t size = 0;                      ///< Size in bytes of packet
};

// MDL3 Sub-Packet Offsets within Packet (0x10 bytes).
struct BmdMdl3SubPacketLocation {
    uint16_t channelColorOffset = 0;        ///< Channel color instructions offset
    uint16_t channelControlOffset = 0;      ///< Channel control instructions offset
    uint16_t textureGenOffset = 0;          ///< Texture generator instructions offset
    uint16_t textureOffset = 0;             ///< Texture instructions offset
    uint16_t tevOffset = 0;                 ///< TEV instructions offset
    uint16_t pixelOffset = 0;               ///< Pixel engine instructions offset
    uint32_t padding = 0;                   ///< Alignment padding
};

// Texture Image Library Block (0x14 bytes header).
struct BmdTex1Block {
    uint32_t tag = 0x54455831;              ///< Magic 'TEX1'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t textureCount = 0;              ///< Number of textures
    uint16_t padding = 0;                   ///< Padding bytes
    uint32_t textureHeaderOffset = 0x14;    ///< Offset to texture header descriptors (0x20 bytes each)
    uint32_t nameTableOffset = 0;           ///< Offset to texture name table
};

// Texture Image Descriptor Entry (0x20 bytes).
struct BmdTextureHeader {
    uint8_t format = 0;                     ///< GX texture format (I4, I8, IA4, IA8, RGB565, RGB5A3, RGBA8, CI4, CI8, CI14X2, CMPR)
    uint8_t alphaSetting = 0;               ///< Alpha setting mode (0: opaque, 1: 1-bit alpha, 2: 8-bit alpha)
    uint16_t width = 0;                     ///< Width in pixels (must be power of two up to 1024)
    uint16_t height = 0;                    ///< Height in pixels (must be power of two up to 1024)
    uint8_t wrapS = 0;                      ///< Horizontal wrap mode (0: Clamp, 1: Repeat, 2: Mirror)
    uint8_t wrapT = 0;                      ///< Vertical wrap mode (0: Clamp, 1: Repeat, 2: Mirror)
    uint8_t palFormat = 0;                  ///< Palette format for CI formats (0: IA8, 1: RGB565, 2: RGB5A3)
    uint8_t padding09 = 0;                  ///< Padding byte
    uint16_t paletteEntryNum = 0;           ///< Palette color count
    uint32_t paletteOffset = 0;             ///< Offset to palette data (relative to TEX1 block start)
    uint8_t minFilter = 0;                  ///< Minification filter (0: Near, 1: Linear, 2-5: Mipmap)
    uint8_t magFilter = 0;                  ///< Magnification filter (0: Near, 1: Linear)
    uint8_t minLod = 0;                     ///< Min LOD (fixed point: val / 8.0)
    uint8_t maxLod = 0;                     ///< Max LOD (fixed point: val / 8.0)
    uint8_t mipmapCount = 0;                ///< Total mipmap level count
    uint8_t padding15 = 0;                  ///< Padding byte
    int16_t lodBias = 0;                    ///< LOD bias (fixed point: val / 100.0)
    uint32_t imageDataOffset = 0;           ///< Offset to raw pixel data (relative to TEX1 block start)
};

// Precompiled Material Display Lists Block (0x24 bytes header).
struct BmdMdl3Block {
    uint32_t tag = 0x4D444C33;              ///< Magic 'MDL3'
    uint32_t size = 0;                      ///< Block size in bytes
    uint16_t materialCount = 0;             ///< Number of material display lists
    uint16_t padding = 0;                   ///< Padding bytes
    uint32_t dlEntryOffset = 0;             ///< Offset to display list descriptors (offset, size)
    uint32_t patchInfoOffset = 0;           ///< Offset to material patching descriptors (0x10 bytes each)
    uint32_t mtxRegOffset = 0;              ///< Offset to matrix register pairs (regA, regB)
    uint32_t reservedOffset1 = 0;           ///< Reserved offset pointer
    uint32_t reservedOffset2 = 0;           ///< Reserved offset pointer
    uint32_t nameTableOffset = 0;           ///< Offset to display list name table
};

// Top-Level Asset Representation for .bmd and .bdl files.
class BmdFile : public esfa::interface::ParsedAsset {
public:
    BmdFileHeader header;                         ///< File header
    BmdInf1Block inf1;                            ///< Parsed INF1 block header
    BmdVtx1Block vtx1;                            ///< Parsed VTX1 block header
    BmdEvp1Block evp1;                            ///< Parsed EVP1 block header
    BmdDrw1Block drw1;                            ///< Parsed DRW1 block header
    BmdJnt1Block jnt1;                            ///< Parsed JNT1 block header
    BmdShp1Block shp1;                            ///< Parsed SHP1 block header
    BmdMat3Block mat3;                            ///< Parsed MAT3 block header
    BmdTex1Block tex1;                            ///< Parsed TEX1 block header
    BmdMdl3Block mdl3;                            ///< Parsed MDL3 block header (BDL)
    std::vector<BmdJointData> joints;             ///< Joint transform data entries
    std::vector<BmdShapeInitData> shapes;         ///< Shape initialization entries
    std::vector<BmdMaterialEntry> materials;      ///< Material definitions
    std::vector<BmdTextureHeader> textureHeaders; ///< Texture headers
    std::vector<BmdHierarchyNode> hierarchy;      ///< Scenegraph hierarchy nodes
    std::vector<BmdBlock> blocks;                 ///< Raw section blocks
};

void RegisterBmd(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
