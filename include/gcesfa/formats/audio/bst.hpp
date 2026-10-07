#pragma once

/**
 * @file bst.hpp
 *
 * In place byte swapper for the 3 JAudio2 sound tables, which a .baa archive
 * wraps at a hardcoded offset. (BST sound table, BSTN sound name table, BSC sequence collection)
 *
 * References:
 *  - JSystem JAudio2 (JAUSoundTable.cpp, JAUSeqCollection.cpp)
 *  - Twilight Princess Z2AudioLib (Z2SoundInfo.cpp)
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

// Z2Sound Sound Effect Item, item type 0x51 (0x0C bytes).
struct BstZ2SoundSeItem {
    uint8_t priority = 0;                   ///< Playback priority
    uint8_t volume = 0;                     ///< Volume scale over 127
    uint16_t resourceId = 0;                ///< Resource identifier
    uint32_t switchBits = 0;                ///< Audible switch bits (Z2SoundInfo::getSwBit)
    float pitchScale = 0.0f;                ///< Pitch multiplier applied to the sound effect
};

// Z2Sound Sequence Item, item type 0x60 (0x04 bytes).
struct BstZ2SoundSeqItem {
    uint8_t priority = 0;                   ///< Playback priority
    uint8_t volume = 0;                     ///< Volume scale over 127
    uint16_t resourceId = 0;                ///< Sequence resource identifier in the sequence archive
};

// JAudio2 Sound Effect Item, item type 0x50 (0x06 bytes).
struct BstJAudioSeItem {
    uint8_t priority = 0;                   ///< Playback priority
    uint8_t volume = 0;                     ///< Volume scale over 127
    uint16_t audibleSwitch = 0;             ///< Audible switch id
    uint16_t soundSwitch = 0;               ///< Sound switch id
};

// JAudio2 BGM Item, item type 0x60 (0x08 bytes).
struct BstJAudioBgmItem {
    uint8_t priority = 0;                   ///< Playback priority
    uint8_t volume = 0;                     ///< Volume scale over 127
    uint16_t resourceId = 0;                ///< BGM resource identifier
    uint16_t chordResourceId = 0;           ///< Chord table resource identifier
    uint16_t soundSwitch = 0;               ///< Sound switch id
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
