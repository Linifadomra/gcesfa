#pragma once

/**
 * @file bst.hpp
 *
 * In place byte swappers for the three JAudio2 sound tables carried by a .baa
 * archive: the BST sound table, the BSTN sound name table and the BSC sequence
 * collection. They sit at offsets baked into the archive, so every swap is size
 * preserving and only changes the byte order of scalar fields.
 *
 * References:
 *  - JSystem JAudio2 (JAUSoundTable.cpp, JAUSeqCollection.cpp)
 *  - Twilight Princess Z2AudioLib (Z2SoundInfo.cpp)
 *
 * All multi-byte integers in file streams are big-endian.
 */

#include <cstddef>
#include <cstdint>

namespace gcesfa::formats {

// BST and BSTN File Header (0x20 bytes).
struct BstFileHeader {
    uint32_t magic = 0;                     ///< Magic identifier 'BST ' (0x42535420) or 'BSTN' (0x4253544E)
    uint32_t unknown04 = 0;                 ///< Unused header word, zero in every retail table
    uint32_t version = 0;                   ///< Version word, 0x01000000 in every retail table
    uint32_t rootOffset = 0;                ///< Byte offset of the root record, a section count followed by one offset per section
    uint32_t padding[4] = {0};              ///< Alignment padding up to the root record
};

// BSTN Section Header (0x08 bytes), followed by one group offset per group.
struct BstnSectionHeader {
    uint32_t groupCount = 0;                ///< Number of groups in this section, zero offsets marking unused slots
    uint32_t nameOffset = 0;                ///< Byte offset of the section name string, absent from a BST section
};

// BST and BSTN Group Header (0x08 bytes), followed by one item word per item.
struct BstGroupHeader {
    uint32_t itemCount = 0;                 ///< Number of item words, a name offset in a BSTN, or a type byte plus a 24 bit record offset in a BST
    uint32_t nameOffset = 0;                ///< Byte offset of the group name string, zero in a BST
};

// BST Sound Effect Item, item type 0x5x (0x0C bytes).
struct BstSeItem {
    uint8_t priority = 0;                   ///< Playback priority
    uint8_t volume = 0;                     ///< Volume scale over 127
    uint16_t resourceId = 0;                ///< Resource identifier
    uint32_t switchBits = 0;                ///< Audible switch bits (Z2SoundInfo::getSwBit)
    float pitchScale = 0.0f;                ///< Pitch multiplier applied to the sound effect
};

// BST Sequence Item, item type 0x6x (0x04 bytes).
struct BstSeqItem {
    uint8_t priority = 0;                   ///< Playback priority
    uint8_t volume = 0;                     ///< Volume scale over 127
    uint16_t resourceId = 0;                ///< Sequence resource identifier in the sequence archive
};

// BST Stream Item, item type 0x7x (0x08 bytes).
struct BstStreamItem {
    uint8_t priority = 0;                   ///< Playback priority
    uint8_t volume = 0;                     ///< Volume scale over 127
    uint16_t resourceId = 0;                ///< Packed pan selectors, two bits per stream channel
    uint32_t filePathOffset = 0;            ///< Byte offset of the stream file path string
};

// BSC File Header (0x08 bytes), followed by one table offset per category.
struct BscFileHeader {
    int8_t magic1 = 'S';                    ///< First magic byte 'S', compared as a single byte and never reordered
    int8_t magic2 = 'C';                    ///< Second magic byte 'C', compared as a single byte and never reordered
    uint16_t numSoundCategories = 0;        ///< Number of sound effect categories, one table offset each
    uint32_t sectionSize = 0;               ///< Size of the whole collection in bytes
};

/// Swaps a BST sound table in place without changing its size or layout.
void SwapBstInPlace(uint8_t* data, size_t size);

/// Swaps a BSTN sound name table in place without changing its size or layout.
void SwapBstnInPlace(uint8_t* data, size_t size);

/// Swaps a BSC sequence collection in place. The BMS sequence data it points at
/// is a variable length opcode stream with no addressable scalars and is untouched.
void SwapBscInPlace(uint8_t* data, size_t size);

} // namespace gcesfa::formats
