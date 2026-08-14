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
#include <memory>
#include <string>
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

struct BloScrnHeader {
    uint32_t tag = 0x5343524E;         // 'SCRN'
    uint32_t type = 0x626C6F32;        // 'blo1' or 'blo2'
    uint32_t fileSize = 0;
    uint32_t blockNum = 0;
    uint8_t padding[16] = {0};
};

struct BloInf1Block {
    uint32_t tag = 0x494E4631;         // 'INF1'
    uint32_t size = 0;
    uint16_t width = 0;
    uint16_t height = 0;
    uint8_t color[4] = {0};
    std::vector<uint8_t> extra;
};

struct BloResRefBlock {
    uint32_t tag = 0;                  // 'TEX1' or 'FNT1'
    uint32_t size = 0;
    uint16_t count = 0;
    uint16_t padding = 0xFFFF;
    uint32_t stringBlockOffset = 0x10;
    std::vector<uint8_t> data;
};

struct BloMatInitData {
    uint8_t materialMode = 0;
    uint8_t cullModeIndex = 0xFF;
    uint8_t colorChanNumIndex = 0xFF;
    uint8_t texGenNumIndex = 0xFF;
    uint8_t tevStageNumIndex = 0xFF;
    uint8_t ditherIndex = 0xFF;
    uint8_t materialAlphaCalc = 0;
    uint8_t reserved07 = 0;
    uint16_t matColorIndices[2] = {0xFFFF, 0xFFFF};
    uint16_t colorChanIndices[4] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
    uint16_t texCoordIndices[8] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
    uint16_t texMtxIndices[10] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
    uint16_t texNoIndices[8] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
    uint16_t fontNoIndex = 0xFFFF;
    uint16_t tevKColorIndices[4] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
    uint8_t tevKColorSel[16] = {0};
    uint8_t tevKAlphaSel[16] = {0};
    uint16_t tevOrderIndices[16] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
                                    0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
    uint16_t tevColorIndices[4] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
    uint16_t tevStageIndices[16] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
                                    0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
    uint16_t tevSwapModeIndices[16] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
                                       0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
    uint16_t tevSwapModeTableIndices[4] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
    uint16_t alphaCompIndex = 0xFFFF;
    uint16_t blendIndex = 0xFFFF;
    uint16_t reservedE6 = 0xFFFF;
};

struct BloTexMtxInfo {
    uint8_t texMtxType = 0;
    uint8_t center = 0;
    uint16_t padding = 0;
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    float rot = 0.0f;
    float transX = 0.0f;
    float transY = 0.0f;
    float centerS = 0.0f;
    float centerT = 0.0f;
    float centerW = 0.0f;
};

struct BloMat1Block {
    uint32_t tag = 0x4D415431;         // 'MAT1'
    uint32_t size = 0;
    uint16_t materialNum = 0;
    uint16_t padding = 0;
    uint32_t offsets[23] = {0};

    std::vector<BloMatInitData> initData;
    std::vector<uint16_t> matIndices;
    std::vector<uint8_t> resNTAB;
    std::vector<uint8_t> indData;
    std::vector<uint32_t> cullModes;
    std::vector<uint8_t> matColors;
    std::vector<uint8_t> colorChanNum;
    std::vector<uint8_t> colorChanInfo;
    std::vector<uint8_t> texGenNum;
    std::vector<uint8_t> texCoordInfo;
    std::vector<BloTexMtxInfo> texMtxInfo;
    std::vector<uint16_t> texNumbers;
    std::vector<uint16_t> fontNumbers;
    std::vector<uint8_t> tevOrderInfo;
    std::vector<int16_t> tevColors;
    std::vector<uint8_t> tevKColors;
    std::vector<uint8_t> tevStageNum;
    std::vector<uint8_t> tevStageInfo;
    std::vector<uint8_t> tevSwapModeInfo;
    std::vector<uint8_t> tevSwapModeTableInfo;
    std::vector<uint8_t> alphaCompInfo;
    std::vector<uint8_t> blendInfo;
    std::vector<uint8_t> dither;
    std::vector<uint8_t> extraPadding;
};

struct BloPaneInfo {
    uint32_t tag = 0x50414E32;         // 'PAN2' or 'PAN1'
    uint32_t size = 0x48;
    uint16_t connectParent = 0;
    uint16_t userFlags = 0;
    uint8_t visible = 1;
    uint8_t basePosition = 0;
    uint16_t reserved0E = 0;
    uint64_t infoTag = 0;
    uint64_t userInfoTag = 0;
    float width = 0.0f;
    float height = 0.0f;
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    float rotateX = 0.0f;
    float rotateY = 0.0f;
    float rotateZ = 0.0f;
    float translateX = 0.0f;
    float translateY = 0.0f;
    uint32_t reserved44 = 0;
};

struct BloPic2Block {
    uint32_t tag = 0x50494332;         // 'PIC2' or 'PIC1'
    uint32_t size = 0;
    BloPaneInfo pane;
    uint16_t reserved00 = 0;
    uint16_t materialNum = 0;
    uint16_t materialIndex = 0xFFFF;
    uint16_t reserved06 = 0;
    uint16_t textureBindingIDs[4] = {0};
    int16_t cornerOffsets[4][2] = {{0}};
    uint8_t cornerColors[4][4] = {{255, 255, 255, 255}, {255, 255, 255, 255},
                                  {255, 255, 255, 255}, {255, 255, 255, 255}};
};

struct BloTbx2Block {
    uint32_t tag = 0x54425832;         // 'TBX2' or 'TBX1'
    uint32_t size = 0;
    BloPaneInfo pane;
    uint16_t reserved00 = 0;
    uint16_t reserved02 = 0;
    uint16_t materialNum = 0xFFFF;
    int16_t charSpace = 0;
    int16_t lineSpace = 0;
    uint16_t fontSizeX = 16;
    uint16_t fontSizeY = 16;
    uint8_t hBind = 0;
    uint8_t vBind = 0;
    uint32_t charColor = 0xFFFFFFFF;
    uint32_t gradColor = 0xFFFFFFFF;
    uint8_t connected = 0;
    uint8_t reserved19[3] = {0};
    uint16_t textLength = 0;
    uint16_t reserved1E = 0;
    std::vector<uint8_t> stringData;
};

struct BloWin2Block {
    uint32_t tag = 0x57494E32;         // 'WIN2' or 'WIN1'
    uint32_t size = 0;
    BloPaneInfo pane;
    uint32_t frameTextures[4] = {0};
    uint16_t frameMaterialIndices[4] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
    uint8_t wrapMode = 0;
    uint8_t reserved19 = 0;
    uint16_t contentX = 0;
    uint16_t contentY = 0;
    uint16_t contentWidth = 0;
    uint16_t contentHeight = 0;
    uint16_t materialNum = 0;
    uint16_t contentsMaterialIndex = 0xFFFF;
    uint16_t reserved26 = 0;
    uint16_t frameTextureIDs[4] = {0};
    uint32_t cornerColors[4] = {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF};
};

struct BloGenericBlock {
    uint32_t tag = 0;
    uint32_t size = 0;
    std::vector<uint8_t> data;
};

struct BloBlockItem {
    uint32_t tag = 0;
    BloBlockKind kind = BloBlockKind::Generic;

    BloInf1Block inf1;
    BloResRefBlock resRef;
    BloMat1Block mat1;
    BloPaneInfo pan2;
    BloPic2Block pic2;
    BloTbx2Block tbx2;
    BloWin2Block win2;
    BloGenericBlock generic;
};

class BloFile : public esfa::interface::ParsedAsset {
public:
    BloScrnHeader header;
    std::vector<BloBlockItem> blocks;
};

void RegisterBlo(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
