#pragma once

/**
 * @file aaf.hpp
 *
 * In place byte swapper and data model for the JAudio init data (.aaf) container.
 * @warning This is not "Advanced Authoring Format" of the same extension.
 *
 * References:
 *  - JSystem JAudio2 (JAIInitData.cpp, JAIFx.cpp, InitData.h, Fx.h)
 *  - CloudModding ZGCN Wiki, "AAF" (https://wiki.cloudmodding.com/zgcn/AAF)
 *
 * All multi-byte integers in file streams are big-endian.
 */

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// Tag ids of the init-data record stream.
enum AafTag : uint32_t {
    AafTag_End        = 0, ///< End of the record stream
    AafTag_Bst        = 1, ///< BST (Binary Sound Table) pointer
    AafTag_IbnkTable  = 2, ///< IBNK pointer table, inline
    AafTag_WsysTable  = 3, ///< WSYS pointer table, inline
    AafTag_Bsc        = 4, ///< BSC (Binary Sequence Collection) pointer
    AafTag_Bsm        = 5, ///< BSM (Binary Stream Map) pointer
    AafTag_SoundScene = 6, ///< Sound scene table pointer
    AafTag_FxScene    = 7, ///< DSP FX scene blob pointer
    AafTag_Raw        = 8, ///< Raw blob pointer
};

// (offset, size, type/flags) int32 triplet, 0x0C bytes.
struct AafPointer {
    uint32_t offset = 0; ///< Byte offset of the target blob from the file start
    uint32_t size = 0;   ///< Byte size of the target blob
    uint32_t type = 0;   ///< Record type, or flags for pointer table entries
};

// One record of the tag stream, in file order.
struct AafRecord {
    AafTag tag = AafTag_End;       ///< Record tag
    AafPointer pointer{};          ///< Argument triplet of a pointer record
    std::vector<AafPointer> table; ///< Entries of an inline IBNK/WSYS table
    std::vector<uint32_t> opaque;  ///< Words of an unknown record, up to and including the zero
};

// Tag 6: sound scene table, a u32 scene count followed by one u32 byte offset per scene.
struct AafSoundSceneTable {
    uint32_t sceneCount = 0;            ///< Number of scenes
    std::vector<uint32_t> sceneOffsets; ///< Byte offsets of each scene, relative to the table
};

// Tag 7: one JASDsp::FxlineConfig_ line (0x20 bytes).
struct AafFxLineConfig {
    uint8_t mStatus = 0;       ///< Effect enable flag, copied to JASDsp::Fxline::mBufferStatus
    uint16_t mSendA = 0;       ///< First send selector, an index into JASDsp::SEND_TABLE
    int16_t mSendAValue = 0;   ///< Value applied to the first send
    uint16_t mSendB = 0;       ///< Second send selector, an index into JASDsp::SEND_TABLE
    int16_t mSendBValue = 0;   ///< Value applied to the second send
    uint32_t mBufferCount = 0; ///< Number of 0xA0-byte effect buffers
    int16_t mParams[8] = {};   ///< Eight pass-through effect parameters
};

// Tag 7: DSP FX scene blob (JAInter::Fx::Init plus four FxlineConfig_ lines per scene).
struct AafFxScene {
    uint32_t mSceneMax = 0;                             ///< Number of scenes
    uint32_t mBufferMax1 = 0;                           ///< Buffer maximum for FX line 1
    uint32_t mBufferMax2 = 0;                           ///< Buffer maximum for FX line 2
    uint32_t mBufferMax3 = 0;                           ///< Buffer maximum for FX line 3
    uint32_t mBufferMax4 = 0;                           ///< Buffer maximum for FX line 4
    std::vector<uint32_t> mSceneOffsets;                ///< Byte offsets of each scene block, relative to the blob
    std::vector<std::array<AafFxLineConfig, 4>> mLines; ///< Four FX lines per scene
};

// Top-Level Asset Representation for .aaf files.
class AafFile : public esfa::interface::ParsedAsset {
public:
    std::vector<AafRecord> records; ///< Parsed tag stream, in file order
    std::vector<uint8_t> payload;   ///< Bytes from the end of the tag stream to EOF
    uint32_t streamSize = 0;        ///< Byte size of the tag stream
};

/// Swaps the .aaf container in place.
void SwapAafInPlace(uint8_t* data, size_t size, bool dataIsBigEndian = true);

void RegisterAaf(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
