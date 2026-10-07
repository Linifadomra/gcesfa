/**
 * @file bst.cpp
 *
 * In place byte swappers for the JSystem JAudio2 BST sound table, BSTN sound name
 * table and BSC sound effect sequence collection.
 *
 * References:
 *  - JSystem JAudio2 (JAUSoundTable.h, JAUSoundTable.cpp, JAUSeqCollection.h,
 *    JAUSeqCollection.cpp, JAUSectionHeap.cpp, JAUAudioArcLoader.cpp)
 *  - Twilight Princess Z2AudioLib (Z2SoundInfo.cpp)
 */

#include "gcesfa/formats/audio/bst.hpp"

#include <cstddef>
#include <cstdint>
#include <set>
#include <stdexcept>
#include <string>

namespace {

using gcesfa::formats::BscFileHeader;
using gcesfa::formats::BstFileHeader;
using gcesfa::formats::BstGroupHeader;
using gcesfa::formats::BstnSectionHeader;
using gcesfa::formats::BstZ2SoundSeItem;
using gcesfa::formats::BstZ2SoundSeqItem;
using gcesfa::formats::BstStreamItem;
using gcesfa::formats::BstJAudioSeItem;
using gcesfa::formats::BstJAudioBgmItem;

constexpr uint32_t kBstMagic = 0x42535420;
constexpr uint32_t kBstnMagic = 0x4253544E;
constexpr uint32_t kBstItemOffsetMask = 0x00FFFFFF;
constexpr uint32_t kBstItemTypeShift = 24;
constexpr uint32_t kBstItemTypeMask = 0xF0;
constexpr uint32_t kBstItemTypeSoundEffect = 0x50;
constexpr uint32_t kBstItemTypeSequence = 0x60;
constexpr uint32_t kBstItemTypeStream = 0x70;
constexpr size_t kBstSectionHeaderSize = sizeof(uint32_t);
constexpr int8_t kBscMagic1 = 'S';
constexpr int8_t kBscMagic2 = 'C';

uint32_t Load32(const uint8_t* field, bool bigEndian)
{
    if (bigEndian) {
        return (static_cast<uint32_t>(field[0]) << 24) | (static_cast<uint32_t>(field[1]) << 16) |
               (static_cast<uint32_t>(field[2]) << 8) | static_cast<uint32_t>(field[3]);
    }

    return (static_cast<uint32_t>(field[3]) << 24) | (static_cast<uint32_t>(field[2]) << 16) |
           (static_cast<uint32_t>(field[1]) << 8) | static_cast<uint32_t>(field[0]);
}

uint16_t Load16(const uint8_t* field, bool bigEndian)
{
    if (bigEndian) {
        return static_cast<uint16_t>((static_cast<uint32_t>(field[0]) << 8) |
                                     static_cast<uint32_t>(field[1]));
    }

    return static_cast<uint16_t>((static_cast<uint32_t>(field[1]) << 8) |
                                 static_cast<uint32_t>(field[0]));
}

void RequireRange(size_t size, size_t offset, size_t length, const char* context)
{
    if (size < length || offset > size - length) {
        throw std::runtime_error(std::string(context) + ": field at offset " +
                                 std::to_string(offset) + " runs past the end of the " +
                                 std::to_string(size) + " byte buffer");
    }
}

void RequireTable(size_t size, size_t offset, uint32_t count, const char* context)
{
    if (offset > size || count > (size - offset) / sizeof(uint32_t)) {
        throw std::runtime_error(std::string(context) + ": table of " + std::to_string(count) +
                                 " entries at offset " + std::to_string(offset) +
                                 " runs past the end of the " + std::to_string(size) +
                                 " byte buffer");
    }
}

uint32_t Read32(const uint8_t* data, size_t size, size_t offset, bool bigEndian, const char* context)
{
    RequireRange(size, offset, sizeof(uint32_t), context);
    return Load32(data + offset, bigEndian);
}

void Reverse32(uint8_t* data, size_t size, size_t offset, const char* context)
{
    RequireRange(size, offset, sizeof(uint32_t), context);

    uint8_t* field = data + offset;
    const uint8_t byte0 = field[0];
    const uint8_t byte1 = field[1];
    field[0] = field[3];
    field[1] = field[2];
    field[2] = byte1;
    field[3] = byte0;
}

void Reverse16(uint8_t* data, size_t size, size_t offset, const char* context)
{
    RequireRange(size, offset, sizeof(uint16_t), context);

    uint8_t* field = data + offset;
    const uint8_t byte0 = field[0];
    field[0] = field[1];
    field[1] = byte0;
}

bool DetectSoundTableEndian(const uint8_t* data, uint32_t magic, const char* expected, const char* context)
{
    if (Load32(data, true) == magic) {
        return true;
    }

    if (Load32(data, false) == magic) {
        return false;
    }

    throw std::runtime_error(std::string(context) + ": bad magic, expected " + expected);
}

void SwapSoundTableHeader(uint8_t* data, size_t size, const char* context)
{
    Reverse32(data, size, offsetof(BstFileHeader, magic), context);
    Reverse32(data, size, offsetof(BstFileHeader, unknown04), context);
    Reverse32(data, size, offsetof(BstFileHeader, version), context);
    Reverse32(data, size, offsetof(BstFileHeader, rootOffset), context);
}

void SwapBstItem(uint8_t* data, size_t size, uint32_t itemOffset, uint32_t itemType, bool z2Layout, const char* context)
{
    switch (itemType & kBstItemTypeMask) {
    case kBstItemTypeSoundEffect:
        if (z2Layout) { // Z2Sound
            RequireRange(size, itemOffset, sizeof(BstZ2SoundSeItem), context);
            Reverse16(data, size, itemOffset + offsetof(BstZ2SoundSeItem, resourceId), context);
            Reverse32(data, size, itemOffset + offsetof(BstZ2SoundSeItem, switchBits), context);
            Reverse32(data, size, itemOffset + offsetof(BstZ2SoundSeItem, pitchScale), context);
        } else { // JAudio
            RequireRange(size, itemOffset, sizeof(BstJAudioSeItem), context);
            Reverse16(data, size, itemOffset + offsetof(BstJAudioSeItem, audibleSwitch), context);
            Reverse16(data, size, itemOffset + offsetof(BstJAudioSeItem, soundSwitch), context);
        }
        break;
    case kBstItemTypeSequence:
        if (z2Layout) { // Z2Sound
            RequireRange(size, itemOffset, sizeof(BstZ2SoundSeqItem), context);
            Reverse16(data, size, itemOffset + offsetof(BstZ2SoundSeqItem, resourceId), context);
        } else { // JAudio
            RequireRange(size, itemOffset, sizeof(BstJAudioBgmItem), context);
            Reverse16(data, size, itemOffset + offsetof(BstJAudioBgmItem, resourceId), context);
            Reverse16(data, size, itemOffset + offsetof(BstJAudioBgmItem, chordResourceId), context);
            Reverse16(data, size, itemOffset + offsetof(BstJAudioBgmItem, soundSwitch), context);
        }
        break;
    case kBstItemTypeStream:
        RequireRange(size, itemOffset, sizeof(BstStreamItem), context);
        Reverse16(data, size, itemOffset + offsetof(BstStreamItem, resourceId), context);
        Reverse32(data, size, itemOffset + offsetof(BstStreamItem, filePathOffset), context);
        break;
    default:
        throw std::runtime_error(std::string(context) + ": unknown item type " +
                                 std::to_string(itemType) + " at offset " +
                                 std::to_string(itemOffset));
    }
}

bool BscTablesInBounds(const uint8_t* data, size_t size, bool bigEndian)
{
    const uint32_t categoryCount = Load16(data + offsetof(BscFileHeader, numSoundCategories), bigEndian);
    const uint32_t sectionSize = Load32(data + offsetof(BscFileHeader, sectionSize), bigEndian);

    if (sectionSize > size) {
        return false;
    }

    if (categoryCount > (size - sizeof(BscFileHeader)) / sizeof(uint32_t)) {
        return false;
    }

    const size_t tableStart = sizeof(BscFileHeader) +
                              static_cast<size_t>(categoryCount) * sizeof(uint32_t);

    for (uint32_t i = 0; i < categoryCount; ++i) {
        const uint32_t tableOffset =
            Load32(data + sizeof(BscFileHeader) + static_cast<size_t>(i) * sizeof(uint32_t), bigEndian);

        if (tableOffset < tableStart || tableOffset > size - sizeof(uint32_t)) {
            return false;
        }

        const uint32_t entryCount = Load32(data + tableOffset, bigEndian);

        if (entryCount > (size - tableOffset - sizeof(uint32_t)) / sizeof(uint32_t)) {
            return false;
        }
    }

    return true;
}

} // anonymous namespace

void gcesfa::formats::SwapBstInPlace(uint8_t* data, size_t size)
{
    const char* const context = "SwapBstInPlace";

    if (size < sizeof(BstFileHeader)) {
        throw std::runtime_error(std::string(context) + ": buffer smaller than BST header");
    }

    const bool bigEndian = DetectSoundTableEndian(data, kBstMagic, "BST ", context);
    const uint32_t rootOffset = Read32(data, size, offsetof(BstFileHeader, rootOffset), bigEndian, context);

    // We are looking at the first item
    // If it's JAudio then it will have 0x50 byte, 0x51 if it's Z2Sound
    const uint32_t firstSection = Read32(data, size, rootOffset + sizeof(uint32_t), bigEndian, context);
    const uint32_t firstGroup = Read32(data, size, firstSection + sizeof(uint32_t), bigEndian, context);
    const uint32_t firstItem = Read32(data, size, firstGroup + sizeof(BstGroupHeader), bigEndian, context);
    const uint32_t firstType = firstItem >> kBstItemTypeShift;
    const bool z2Layout = (firstType & kBstItemTypeMask) == kBstItemTypeSoundEffect && (firstType & 0x0F) != 0;

    SwapSoundTableHeader(data, size, context);

    const uint32_t sectionCount = Read32(data, size, rootOffset, bigEndian, context);
    RequireTable(size, rootOffset + sizeof(uint32_t), sectionCount, context);
    Reverse32(data, size, rootOffset, context);

    std::set<uint32_t> visited;

    for (uint32_t i = 0; i < sectionCount; ++i) {
        const size_t sectionEntry = static_cast<size_t>(rootOffset) + sizeof(uint32_t) +
                                    static_cast<size_t>(i) * sizeof(uint32_t);
        const uint32_t sectionOffset = Read32(data, size, sectionEntry, bigEndian, context);
        Reverse32(data, size, sectionEntry, context);

        if (sectionOffset == 0 || !visited.insert(sectionOffset).second) {
            continue;
        }

        const uint32_t groupCount = Read32(data, size, sectionOffset, bigEndian, context);
        RequireTable(size, sectionOffset + kBstSectionHeaderSize, groupCount, context);
        Reverse32(data, size, sectionOffset, context);

        for (uint32_t j = 0; j < groupCount; ++j) {
            const size_t groupEntry = static_cast<size_t>(sectionOffset) + kBstSectionHeaderSize +
                                      static_cast<size_t>(j) * sizeof(uint32_t);
            const uint32_t groupOffset = Read32(data, size, groupEntry, bigEndian, context);
            Reverse32(data, size, groupEntry, context);

            if (groupOffset == 0 || !visited.insert(groupOffset).second) {
                continue;
            }

            const uint32_t itemCount =
                Read32(data, size, groupOffset + offsetof(BstGroupHeader, itemCount), bigEndian, context);
            RequireTable(size, groupOffset + sizeof(BstGroupHeader), itemCount, context);
            Reverse32(data, size, groupOffset + offsetof(BstGroupHeader, itemCount), context);
            Reverse32(data, size, groupOffset + offsetof(BstGroupHeader, nameOffset), context);

            for (uint32_t k = 0; k < itemCount; ++k) {
                const size_t itemEntry = static_cast<size_t>(groupOffset) + sizeof(BstGroupHeader) +
                                         static_cast<size_t>(k) * sizeof(uint32_t);
                const uint32_t item = Read32(data, size, itemEntry, bigEndian, context);
                Reverse32(data, size, itemEntry, context);

                const uint32_t itemOffset = item & kBstItemOffsetMask;

                if (itemOffset == 0 || !visited.insert(itemOffset).second) {
                    continue;
                }

                SwapBstItem(data, size, itemOffset, item >> kBstItemTypeShift, z2Layout, context);
            }
        }
    }
}

void gcesfa::formats::SwapBstnInPlace(uint8_t* data, size_t size)
{
    const char* const context = "SwapBstnInPlace";

    if (size < sizeof(BstFileHeader)) {
        throw std::runtime_error(std::string(context) + ": buffer smaller than BSTN header");
    }

    const bool bigEndian = DetectSoundTableEndian(data, kBstnMagic, "BSTN", context);
    const uint32_t rootOffset = Read32(data, size, offsetof(BstFileHeader, rootOffset), bigEndian, context);
    SwapSoundTableHeader(data, size, context);

    const uint32_t sectionCount = Read32(data, size, rootOffset, bigEndian, context);
    RequireTable(size, rootOffset + sizeof(uint32_t), sectionCount, context);
    Reverse32(data, size, rootOffset, context);

    std::set<uint32_t> visited;

    for (uint32_t i = 0; i < sectionCount; ++i) {
        const size_t sectionEntry = static_cast<size_t>(rootOffset) + sizeof(uint32_t) +
                                    static_cast<size_t>(i) * sizeof(uint32_t);
        const uint32_t sectionOffset = Read32(data, size, sectionEntry, bigEndian, context);
        Reverse32(data, size, sectionEntry, context);

        if (sectionOffset == 0 || !visited.insert(sectionOffset).second) {
            continue;
        }

        const uint32_t groupCount =
            Read32(data, size, sectionOffset + offsetof(BstnSectionHeader, groupCount), bigEndian, context);
        RequireTable(size, sectionOffset + sizeof(BstnSectionHeader), groupCount, context);
        Reverse32(data, size, sectionOffset + offsetof(BstnSectionHeader, groupCount), context);
        Reverse32(data, size, sectionOffset + offsetof(BstnSectionHeader, nameOffset), context);

        for (uint32_t j = 0; j < groupCount; ++j) {
            const size_t groupEntry = static_cast<size_t>(sectionOffset) + sizeof(BstnSectionHeader) +
                                      static_cast<size_t>(j) * sizeof(uint32_t);
            const uint32_t groupOffset = Read32(data, size, groupEntry, bigEndian, context);
            Reverse32(data, size, groupEntry, context);

            if (groupOffset == 0 || !visited.insert(groupOffset).second) {
                continue;
            }

            const uint32_t itemCount =
                Read32(data, size, groupOffset + offsetof(BstGroupHeader, itemCount), bigEndian, context);
            RequireTable(size, groupOffset + sizeof(BstGroupHeader), itemCount, context);
            Reverse32(data, size, groupOffset + offsetof(BstGroupHeader, itemCount), context);
            Reverse32(data, size, groupOffset + offsetof(BstGroupHeader, nameOffset), context);

            for (uint32_t k = 0; k < itemCount; ++k) {
                const size_t nameEntry = static_cast<size_t>(groupOffset) + sizeof(BstGroupHeader) +
                                         static_cast<size_t>(k) * sizeof(uint32_t);
                const uint32_t nameOffset = Read32(data, size, nameEntry, bigEndian, context);

                if (nameOffset >= size) {
                    throw std::runtime_error(std::string(context) + ": name offset " +
                                             std::to_string(nameOffset) +
                                             " runs past the end of the " + std::to_string(size) +
                                             " byte buffer");
                }

                Reverse32(data, size, nameEntry, context);
            }
        }
    }
}

void gcesfa::formats::SwapBscInPlace(uint8_t* data, size_t size)
{
    const char* const context = "SwapBscInPlace";

    if (size < sizeof(BscFileHeader)) {
        throw std::runtime_error(std::string(context) + ": buffer smaller than BSC header");
    }

    if (static_cast<int8_t>(data[offsetof(BscFileHeader, magic1)]) != kBscMagic1 ||
        static_cast<int8_t>(data[offsetof(BscFileHeader, magic2)]) != kBscMagic2) {
        throw std::runtime_error(std::string(context) + ": bad magic, expected SC");
    }

    bool bigEndian = true;

    if (!BscTablesInBounds(data, size, true)) {
        if (!BscTablesInBounds(data, size, false)) {
            throw std::runtime_error(std::string(context) +
                                     ": category tables run past the end of the " +
                                     std::to_string(size) + " byte buffer");
        }

        bigEndian = false;
    }

    const uint32_t categoryCount =
        Load16(data + offsetof(BscFileHeader, numSoundCategories), bigEndian);
    Reverse16(data, size, offsetof(BscFileHeader, numSoundCategories), context);
    Reverse32(data, size, offsetof(BscFileHeader, sectionSize), context);

    std::set<uint32_t> visited;

    for (uint32_t i = 0; i < categoryCount; ++i) {
        const size_t tableEntry = sizeof(BscFileHeader) + static_cast<size_t>(i) * sizeof(uint32_t);
        const uint32_t tableOffset = Read32(data, size, tableEntry, bigEndian, context);
        Reverse32(data, size, tableEntry, context);

        if (!visited.insert(tableOffset).second) {
            continue;
        }

        const uint32_t entryCount = Read32(data, size, tableOffset, bigEndian, context);
        RequireTable(size, tableOffset + sizeof(uint32_t), entryCount, context);
        Reverse32(data, size, tableOffset, context);

        for (uint32_t j = 0; j < entryCount; ++j) {
            const size_t sequenceEntry = static_cast<size_t>(tableOffset) + sizeof(uint32_t) +
                                         static_cast<size_t>(j) * sizeof(uint32_t);
            const uint32_t sequenceOffset = Read32(data, size, sequenceEntry, bigEndian, context);

            if (sequenceOffset >= size) {
                throw std::runtime_error(std::string(context) + ": sequence offset " +
                                         std::to_string(sequenceOffset) +
                                         " runs past the end of the " + std::to_string(size) +
                                         " byte buffer");
            }

            Reverse32(data, size, sequenceEntry, context);
        }
    }
}
