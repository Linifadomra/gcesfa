#pragma once

/**
 * @file blo.hpp
 *
 * Data model and reader/writer for the Nintendo J2D Screen (.blo) layout format.
 *
 * References:
 *  - https://pikmintkb.com/wiki/BLO_file
 *  - https://github.com/arookas/blojob
 *  - https://github.com/RenolY2/pyblo2
 *  - JSystem J2DGraph specification (J2DScreen, J2DMaterialFactory, J2DPane)
 */

#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

enum class BloBlockKind {
    Inf1,
    Tex1,
    Fnt1,
    Mat1,
    Pan2,
    Pic2,
    Tbx2,
    Win2,
    Generic,
};

// Screen File Header (0x20 bytes).
struct BloScrnHeader {
    uint32_t tag = 0x5343524E;         ///< FourCC identifier 'SCRN' (0x5343524E)
    uint32_t type = 0x626C6F32;        ///< Sub-type identifier 'blo1' or 'blo2'
    uint32_t fileSize = 0;             ///< Total file size in bytes
    uint32_t blockNum = 0;             ///< Number of layout blocks in file
    uint8_t padding[16] = {0};         ///< Header padding to 0x20 bytes
};

// Screen Layout Info Block (0x10 bytes).
struct BloInf1Block {
    uint32_t tag = 0x494E4631;         ///< FourCC section tag 'INF1'
    uint32_t size = 0;                 ///< Block size in bytes
    uint16_t width = 0;                ///< Canvas coordinate width in pixels
    uint16_t height = 0;               ///< Canvas coordinate height in pixels
    uint8_t color[4] = {0};            ///< Default background clear color RGBA
    std::vector<uint8_t> extra;        ///< Extra payload bytes
};

// Texture or Font Resource Reference Block (0x10 bytes).
struct BloResRefBlock {
    uint32_t tag = 0;                  ///< FourCC section tag ('TEX1' or 'FNT1')
    uint32_t size = 0;                 ///< Block size in bytes
    uint16_t count = 0;                ///< Number of resource string entries
    uint16_t padding = 0xFFFF;         ///< Alignment padding
    uint32_t stringBlockOffset = 0x10; ///< Offset to string table payload
    std::vector<uint8_t> data;         ///< Resource string table payload
};

// Material Initialization Data (0xE8 bytes). Matches J2DMaterialInitData.
struct BloMatInitData {
    uint8_t materialMode = 0;          ///< Material rendering mode flag
    uint8_t cullModeIndex = 0xFF;      ///< Index into cull mode table
    uint8_t colorChanNumIndex = 0xFF;  ///< Index into color channel count table
    uint8_t texGenNumIndex = 0xFF;     ///< Index into texture coordinate generator count table
    uint8_t tevStageNumIndex = 0xFF;   ///< Index into TEV stage count table
    uint8_t ditherIndex = 0xFF;        ///< Index into dither flag table
    uint8_t materialAlphaCalc = 0;     ///< Alpha calculation mode
    uint8_t reserved07 = 0;            ///< Reserved alignment byte
    uint16_t matColorIndices[2] = {0xFFFF, 0xFFFF}; ///< Material color indices
    uint16_t colorChanIndices[4] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}; ///< Color channel info indices
    uint16_t texCoordIndices[8] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}; ///< TexCoord generator indices
    uint16_t texMtxIndices[10] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}; ///< Texture matrix info indices
    uint16_t texNoIndices[8] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}; ///< Texture index mappings
    uint16_t fontNoIndex = 0xFFFF;     ///< Font index mapping
    uint16_t tevKColorIndices[4] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}; ///< TEV constant color indices
    uint8_t tevKColorSel[16] = {0};    ///< TEV constant color selector registers
    uint8_t tevKAlphaSel[16] = {0};    ///< TEV constant alpha selector registers
    uint16_t tevOrderIndices[16] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
                                    0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}; ///< TEV order configuration indices
    uint16_t tevColorIndices[4] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}; ///< TEV register color indices
    uint16_t tevStageIndices[16] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
                                    0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}; ///< TEV stage configuration indices
    uint16_t tevSwapModeIndices[16] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
                                       0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}; ///< TEV swap mode table indices
    uint16_t tevSwapModeTableIndices[4] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}; ///< TEV swap table mapping indices
    uint16_t alphaCompIndex = 0xFFFF;  ///< Alpha compare table index
    uint16_t blendIndex = 0xFFFF;      ///< Blend mode table index
    uint16_t reservedE6 = 0xFFFF;      ///< Reserved padding field
};

// Texture Matrix Information (0x24 bytes).
struct BloTexMtxInfo {
    uint8_t texMtxType = 0;            ///< Matrix type flags
    uint8_t center = 0;                ///< Matrix center point mode
    uint16_t padding = 0;              ///< Alignment padding
    float scaleX = 1.0f;               ///< Horizontal scale factor
    float scaleY = 1.0f;               ///< Vertical scale factor
    float rot = 0.0f;                  ///< Rotation angle in degrees
    float transX = 0.0f;               ///< Horizontal translation offset
    float transY = 0.0f;               ///< Vertical translation offset
    float centerS = 0.0f;              ///< Center S texture coordinate
    float centerT = 0.0f;              ///< Center T texture coordinate
    float centerW = 0.0f;              ///< Center W texture coordinate
};

// Screen Material Block (0x68 bytes).
struct BloMat1Block {
    uint32_t tag = 0x4D415431;         ///< FourCC section tag 'MAT1'
    uint32_t size = 0;                 ///< Block size in bytes
    uint16_t materialNum = 0;          ///< Number of materials in block
    uint16_t padding = 0;              ///< Alignment padding
    uint32_t offsets[23] = {0};        ///< Section offset pointers table

    std::vector<BloMatInitData> initData;      ///< Material initialisation data
    std::vector<uint16_t> matIndices;          ///< Material index list
    std::vector<uint8_t> resNTAB;              ///< Resource name table
    std::vector<uint8_t> indData;              ///< Indirect texture reference data
    std::vector<uint32_t> cullModes;           ///< Material culling mode flags
    std::vector<uint8_t> matColors;            ///< Material colour register values
    std::vector<uint8_t> colorChanNum;         ///< Number of colour channels per material
    std::vector<uint8_t> colorChanInfo;        ///< Colour channel control information
    std::vector<uint8_t> texGenNum;            ///< Number of texture generators
    std::vector<uint8_t> texCoordInfo;         ///< Texture coordinate generation info
    std::vector<BloTexMtxInfo> texMtxInfo;     ///< Texture matrix info entries
    std::vector<uint16_t> texNumbers;          ///< Texture indices
    std::vector<uint16_t> fontNumbers;         ///< Font indices
    std::vector<uint8_t> tevOrderInfo;         ///< TEV order info
    std::vector<int16_t> tevColors;            ///< TEV colour register values
    std::vector<uint8_t> tevKColors;           ///< TEV constant colour values
    std::vector<uint8_t> tevStageNum;          ///< Number of TEV stages
    std::vector<uint8_t> tevStageInfo;         ///< TEV stage info
    std::vector<uint8_t> tevSwapModeInfo;      ///< TEV swap mode info
    std::vector<uint8_t> tevSwapModeTableInfo; ///< TEV swap mode table entries
    std::vector<uint8_t> alphaCompInfo;        ///< Alpha compare info
    std::vector<uint8_t> blendInfo;            ///< Blend mode info
    std::vector<uint8_t> dither;               ///< Dither flags
    std::vector<uint8_t> extraPadding;         ///< Trailing alignment padding
};

// Base Layout Pane Information (0x48 bytes).
struct BloPaneInfo {
    uint32_t tag = 0x50414E32;         ///< FourCC section tag ('PAN2' or 'PAN1')
    uint32_t size = 0x48;              ///< Pane block size (0x48 bytes)
    uint16_t connectParent = 0;        ///< Connect to parent hierarchy flag
    uint16_t userFlags = 0;            ///< Custom user flags
    uint8_t visible = 1;               ///< Pane visibility flag (1 = visible, 0 = hidden)
    uint8_t basePosition = 0;          ///< Anchor / origin base position
    uint16_t reserved0E = 0;           ///< Alignment padding
    uint64_t infoTag = 0;              ///< 8-character ASCII identifier tag
    uint64_t userInfoTag = 0;          ///< 8-character user identifier tag
    float width = 0.0f;                ///< Pane width in canvas pixels
    float height = 0.0f;               ///< Pane height in canvas pixels
    float scaleX = 1.0f;               ///< Horizontal scale factor
    float scaleY = 1.0f;               ///< Vertical scale factor
    float rotateX = 0.0f;              ///< X rotation angle in degrees
    float rotateY = 0.0f;              ///< Y rotation angle in degrees
    float rotateZ = 0.0f;              ///< Z rotation angle in degrees
    float translateX = 0.0f;           ///< Horizontal translation coordinate
    float translateY = 0.0f;           ///< Vertical translation coordinate
    uint32_t reserved44 = 0;           ///< Reserved alignment field
};

// Picture Pane Block (0x80 bytes).
struct BloPic2Block {
    uint32_t tag = 0x50494332;           ///< FourCC section tag ('PIC2' or 'PIC1')
    uint32_t size = 0;                   ///< Block size in bytes
    BloPaneInfo pane;                    ///< Embedded pane base header (0x48 bytes)
    uint16_t reserved00 = 0;             ///< Reserved field
    uint16_t materialNum = 0;            ///< Number of bound materials
    uint16_t materialIndex = 0xFFFF;     ///< Material index in MAT1 table
    uint16_t reserved06 = 0;             ///< Reserved alignment field
    uint16_t textureBindingIDs[4] = {0}; ///< Bound texture indices
    int16_t cornerOffsets[4][2] = {{0}}; ///< Quad vertex corner offsets
    uint8_t cornerColors[4][4] = {{255, 255, 255, 255}, {255, 255, 255, 255},
                                  {255, 255, 255, 255}, {255, 255, 255, 255}}; ///< Quad corner vertex colors RGBA
};

// Text Box Pane Block (0x70 bytes).
struct BloTbx2Block {
    uint32_t tag = 0x54425832;         ///< FourCC section tag ('TBX2' or 'TBX1')
    uint32_t size = 0;                 ///< Block size in bytes
    BloPaneInfo pane;                  ///< Embedded pane base header (0x48 bytes)
    uint16_t reserved00 = 0;           ///< Reserved field
    uint16_t reserved02 = 0;           ///< Reserved field
    uint16_t materialNum = 0xFFFF;     ///< Bound material index
    int16_t charSpace = 0;             ///< Additional horizontal character spacing
    int16_t lineSpace = 0;             ///< Additional vertical line spacing
    uint16_t fontSizeX = 16;           ///< Glyph rendering width
    uint16_t fontSizeY = 16;           ///< Glyph rendering height
    uint8_t hBind = 0;                 ///< Horizontal text alignment (0 = left, 1 = center, 2 = right)
    uint8_t vBind = 0;                 ///< Vertical text alignment (0 = top, 1 = center, 2 = bottom)
    uint8_t charColor[4] = {255, 255, 255, 255};   ///< Primary text color RGBA
    uint8_t gradColor[4] = {255, 255, 255, 255};   ///< Secondary text gradient color RGBA
    uint8_t connected = 0;             ///< Connected text box flag
    uint8_t reserved19[3] = {0};       ///< Reserved alignment padding
    uint16_t textLength = 0;           ///< Length of text string in bytes
    uint16_t reserved1E = 0;           ///< Reserved alignment padding
    std::vector<uint8_t> stringData;   ///< Text string character data payload
};

// Window Pane Block (0x90 bytes).
struct BloWin2Block {
    uint32_t tag = 0x57494E32;               ///< FourCC section tag ('WIN2' or 'WIN1')
    uint32_t size = 0;                       ///< Block size in bytes
    BloPaneInfo pane;                        ///< Embedded pane base header (0x48 bytes)
    uint32_t frameTextures[4] = {0};         ///< Window border frame texture parameters
    uint16_t frameMaterialIndices[4] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}; ///< Window border frame material indices
    uint8_t wrapMode = 0;                    ///< Frame texture wrap mode
    uint8_t reserved19 = 0;                  ///< Reserved alignment byte
    uint16_t contentX = 0;                   ///< Window content interior X coordinate
    uint16_t contentY = 0;                   ///< Window content interior Y coordinate
    uint16_t contentWidth = 0;               ///< Window content interior width
    uint16_t contentHeight = 0;              ///< Window content interior height
    uint16_t materialNum = 0;                ///< Window contents material count
    uint16_t contentsMaterialIndex = 0xFFFF; ///< Window interior contents material index
    uint16_t reserved26 = 0;                 ///< Reserved alignment field
    uint16_t frameTextureIDs[4] = {0};       ///< Window frame border texture indices
    uint8_t cornerColors[4][4] = {{255, 255, 255, 255}, {255, 255, 255, 255},
                                  {255, 255, 255, 255}, {255, 255, 255, 255}}; ///< Window interior corner colors RGBA, read as bytes and never reordered
};

// Generic Layout Block Header (0x08 bytes).
struct BloGenericBlock {
    uint32_t tag = 0;                  ///< FourCC section tag
    uint32_t size = 0;                 ///< Block size in bytes
    std::vector<uint8_t> data;         ///< Raw block payload
};

// Tagged section item
struct BloBlockItem {
    uint32_t tag = 0;                          ///< FourCC section tag ('SCRN', 'MAT1', ...)
    BloBlockKind kind = BloBlockKind::Generic; ///< Decoded section kind discriminator

    BloInf1Block inf1;                      ///< Screen info section (valid when kind == Inf1)
    BloResRefBlock resRef;                  ///< Resource reference section (kind == ResRef)
    BloMat1Block mat1;                      ///< Material section (kind == Mat1)
    BloPaneInfo pan2;                       ///< Pane section, 'PAN2'/'PAN1' (kind == Pan2)
    BloPic2Block pic2;                      ///< Picture pane section (kind == Pic2)
    BloTbx2Block tbx2;                      ///< Textbox pane section (kind == Tbx2)
    BloWin2Block win2;                      ///< Window pane section (kind == Win2)
    BloGenericBlock generic;                ///< Unrecognised/raw section (kind == Generic)
};

// Top-Level Asset Representation for .blo files.
class BloFile : public esfa::interface::ParsedAsset {
public:
    BloScrnHeader header;              ///< Screen header (0x20 bytes)
    std::vector<BloBlockItem> blocks;  ///< Layout element blocks
};

void RegisterBlo(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
