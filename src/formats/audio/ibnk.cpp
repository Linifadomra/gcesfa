/**
 * @file ibnk.cpp
 *
 * In-place byte swapper for the JSystem JAudio2 IBNK ("instrument bank") blob.
 *
 * References:
 *  - JSystem JAudio2 (JASBNKParser.cpp, JASBNKParser.h)
 */

#include "gcesfa/formats/audio/ibnk.hpp"
#include "gcesfa/utils/endian_utils.hpp"
#include "gcesfa/utils/writer_utils.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"

namespace {

constexpr size_t kFileHeaderSize         = 0x20;
constexpr size_t kHeaderMagicOffset      = 0x00;
constexpr size_t kHeaderSizeOffset       = 0x04;
constexpr size_t kHeaderIdOffset         = 0x08;
constexpr size_t kHeaderVersionOffset    = 0x0C;

constexpr size_t kChunkHeaderSize        = 0x08;
constexpr size_t kChunkTagOffset         = 0x00;
constexpr size_t kChunkSizeOffset        = 0x04;
constexpr size_t kChunkStepBias          = 0x0B;
constexpr size_t kChunkAlignMask         = ~static_cast<size_t>(3);

constexpr size_t kOscSize                = 0x1C;
constexpr size_t kOscMagicOffset         = 0x00;
constexpr size_t kOscRateOffset          = 0x08;
constexpr size_t kOscAttackOffset        = 0x0C;
constexpr size_t kOscReleaseOffset       = 0x10;
constexpr size_t kOscScaleOffset         = 0x14;
constexpr size_t kOscVertexOffset        = 0x18;

constexpr size_t kInstHeaderSize         = 0x08;
constexpr size_t kKeymapHeaderSize       = 0x08;
constexpr size_t kVmapSize               = 0x10;

constexpr size_t kPercHeaderSize         = 0x08;
constexpr size_t kPercCountOffset        = 0x04;
constexpr size_t kPercOffsetsOffset      = 0x08;

constexpr size_t kPmapHeaderSize         = 0x14;
constexpr size_t kPmapVolumeOffset       = 0x04;
constexpr size_t kPmapPitchOffset        = 0x08;
constexpr size_t kPmapReleaseOffset      = 0x0E;
constexpr size_t kPmapOscCountOffset     = 0x10;

constexpr size_t kCountSize              = 0x04;
constexpr size_t kOffsetSize             = 0x04;

constexpr uint32_t kEnvtTag              = 0x454E5654u;
constexpr uint32_t kOsctTag              = 0x4F534354u;
constexpr uint32_t kRandTag              = 0x52414E44u;
constexpr uint32_t kSensTag              = 0x53454E53u;
constexpr uint32_t kInstTag              = 0x494E5354u;
constexpr uint32_t kPmapTag              = 0x504D4150u;
constexpr uint32_t kPercTag              = 0x50455243u;
constexpr uint32_t kListTag              = 0x4C495354u;

constexpr uint32_t kOsciMagic            = 0x4F736369u;
constexpr uint32_t kInstMagic            = 0x496E7374u;
constexpr uint32_t kPercMagic            = 0x50657263u;
constexpr uint32_t kPmapMagic            = 0x506D6170u;
constexpr uint32_t kRandMagic            = 0x52616E64u;
constexpr uint32_t kSensMagic            = 0x53656E73u;
constexpr size_t kEffectSize             = 0x10;
constexpr size_t kEffectFirstFloatOffset = 0x08;
constexpr size_t kEffectSecondFloatOffset = 0x0C;


std::string HexOffset(size_t value)
{
    static const char kDigits[] = "0123456789ABCDEF";
    std::string out;
    do
    {
        out.push_back(kDigits[value & 0xFu]);
        value >>= 4;
    } while (value != 0);
    out.append("x0");
    std::reverse(out.begin(), out.end());
    return out;
}

std::string TagToString(uint32_t tag)
{
    std::string out;
    for (int shift = 24; shift >= 0; shift -= 8)
    {
        const char ch = static_cast<char>((tag >> shift) & 0xFFu);
        out.push_back((ch >= 0x20 && ch < 0x7F) ? ch : '?');
    }
    return out;
}

class IbnkSwapper
{
public:
    IbnkSwapper(uint8_t* data, size_t size, bool dataIsBigEndian)
        : mData(data)
        , mSize(size)
        , mBigEndian(dataIsBigEndian)
    {
    }

    void Run()
    {
        RequireRange(0, kFileHeaderSize, "file header");

        const uint32_t magic = ReadU32(kHeaderMagicOffset, "file header magic");

        if (magic != gcesfa::formats::kIbnkMagic)
        {
            throw std::runtime_error(
                "IBNK magic mismatch: expected 'IBNK', found '" + TagToString(magic) + "'");
        }

        const uint32_t declaredSize = ReadU32(kHeaderSizeOffset, "file header blob size");
        const uint32_t version      = ReadU32(kHeaderVersionOffset, "file header version");

        if (version != gcesfa::formats::kIbnkVersion)
        {
            throw std::runtime_error(
                "IBNK version " + std::to_string(version) +
                " is not supported, only version " +
                std::to_string(gcesfa::formats::kIbnkVersion) + " banks can be swapped");
        }

        if (declaredSize > mSize)
        {
            throw std::runtime_error(
                "IBNK file header declares a blob of " + std::to_string(declaredSize) +
                " bytes but only " + std::to_string(mSize) + " bytes are available");
        }

        SwapU32(kHeaderMagicOffset, "file header magic");
        SwapU32(kHeaderSizeOffset, "file header blob size");
        SwapU32(kHeaderIdOffset, "file header bank id");
        SwapU32(kHeaderVersionOffset, "file header version");

        SwapChunks(declaredSize);
    }

private:
    void RequireRange(size_t offset, size_t length, const char* what) const
    {
        if (offset > mSize || length > mSize - offset)
        {
            throw std::runtime_error(
                std::string("IBNK ") + what + " at offset " + HexOffset(offset) + " needs " +
                std::to_string(length) + " bytes but the blob is only " +
                std::to_string(mSize) + " bytes long");
        }
    }

    size_t ArrayBytes(size_t offset, uint32_t count, size_t stride, const char* what) const
    {
        if (offset > mSize)
        {
            throw std::runtime_error(
                std::string("IBNK ") + what + " starts at offset " + HexOffset(offset) +
                " which is past the end of the " + std::to_string(mSize) + " byte blob");
        }

        if (count > (mSize - offset) / stride)
        {
            throw std::runtime_error(
                std::string("IBNK ") + what + " at offset " + HexOffset(offset) + " declares " +
                std::to_string(count) + " entries which run past the end of the " +
                std::to_string(mSize) + " byte blob");
        }

        return static_cast<size_t>(count) * stride;
    }

    uint32_t ReadU32(size_t offset, const char* what) const
    {
        RequireRange(offset, 4, what);
        if (mBigEndian) {
            return (static_cast<uint32_t>(mData[offset + 0]) << 24) |
                   (static_cast<uint32_t>(mData[offset + 1]) << 16) |
                   (static_cast<uint32_t>(mData[offset + 2]) << 8) |
                    static_cast<uint32_t>(mData[offset + 3]);
        }

        uint32_t value = 0;
        std::memcpy(&value, mData + offset, sizeof(value));
        return value;
    }

    void SwapU32(size_t offset, const char* what)
    {
        RequireRange(offset, 4, what);
        std::swap(mData[offset + 0], mData[offset + 3]);
        std::swap(mData[offset + 1], mData[offset + 2]);
    }

    void SwapU16(size_t offset, const char* what)
    {
        RequireRange(offset, 2, what);
        std::swap(mData[offset + 0], mData[offset + 1]);
    }

    uint32_t SwapCount(size_t offset, const char* what)
    {
        const uint32_t count = ReadU32(offset, what);
        SwapU32(offset, what);
        return count;
    }

    void SwapIndexTable(size_t offset, uint32_t count, const char* what)
    {
        for (uint32_t i = 0; i < count; ++i)
        {
            SwapU32(offset + static_cast<size_t>(i) * kOffsetSize, what);
        }
    }

    void SwapEffectBlock(size_t effect)
    {
        if (!mVisitedEffects.insert(effect).second)
        {
            return;
        }

        RequireRange(effect, kEffectSize, "effect block");

        const uint32_t magic = ReadU32(effect, "effect magic");

        if (magic != kRandMagic && magic != kSensMagic)
        {
            return;
        }

        SwapU32(effect, "effect magic");
        SwapU32(effect + kEffectFirstFloatOffset, "effect first value");
        SwapU32(effect + kEffectSecondFloatOffset, "effect second value");
    }

    void SwapEffectIndexTable(size_t offset, uint32_t count, const char* what)
    {
        for (uint32_t i = 0; i < count; ++i)
        {
            const size_t slot      = offset + static_cast<size_t>(i) * kOffsetSize;
            const uint32_t effect  = ReadU32(slot, what);

            SwapU32(slot, what);

            if (effect != 0)
            {
                SwapEffectBlock(effect);
            }
        }
    }

    void SwapChunks(uint32_t declaredSize)
    {
        size_t offset = kFileHeaderSize;

        while (offset + kChunkHeaderSize <= declaredSize)
        {
            const uint32_t tag = ReadU32(offset + kChunkTagOffset, "chunk tag");

            if (tag == 0)
            {
                break;
            }

            const uint32_t chunkSize = ReadU32(offset + kChunkSizeOffset, "chunk size");

            RequireRange(offset, kChunkHeaderSize + chunkSize, "chunk payload");

            SwapU32(offset + kChunkTagOffset, "chunk tag");
            SwapU32(offset + kChunkSizeOffset, "chunk size");

            SwapChunkPayload(tag, offset + kChunkHeaderSize, chunkSize);

            const size_t next = (offset + kChunkStepBias + chunkSize) & kChunkAlignMask;

            if (next <= offset)
            {
                throw std::runtime_error(
                    "IBNK chunk '" + TagToString(tag) + "' at offset " + HexOffset(offset) +
                    " does not advance the chunk walk");
            }

            offset = next;
        }
    }

    void SwapChunkPayload(uint32_t tag, size_t payload, uint32_t chunkSize)
    {
        switch (tag)
        {
        case kEnvtTag:
            SwapEnvelopeTable(payload, chunkSize);
            break;
        case kOsctTag:
            SwapOscillatorTable(payload);
            break;
        case kListTag:
            SwapProgramList(payload);
            break;
        case kRandTag:
        case kSensTag:
        case kInstTag:
        case kPmapTag:
        case kPercTag:
            if (chunkSize >= kCountSize)
            {
                SwapU32(payload, "container chunk entry count");
            }
            break;
        default:
            break;
        }
    }

    void SwapEnvelopeTable(size_t payload, uint32_t chunkSize)
    {
        RequireRange(payload, chunkSize, "envelope table");

        for (size_t i = 0; i + sizeof(uint16_t) <= chunkSize; i += sizeof(uint16_t))
        {
            SwapU16(payload + i, "envelope point field");
        }
    }

    void SwapOscillatorTable(size_t payload)
    {
        const uint32_t oscCount = ReadU32(payload, "oscillator count");
        const size_t tableBase  = payload + kCountSize;

        ArrayBytes(tableBase, oscCount, kOscSize, "oscillator table");

        SwapU32(payload, "oscillator count");

        for (uint32_t i = 0; i < oscCount; ++i)
        {
            const size_t osc     = tableBase + static_cast<size_t>(i) * kOscSize;
            const uint32_t magic = ReadU32(osc + kOscMagicOffset, "oscillator magic");

            if (magic != kOsciMagic)
            {
                throw std::runtime_error(
                    "IBNK oscillator at offset " + HexOffset(osc) +
                    " has magic '" + TagToString(magic) + "' where 'Osci' was expected");
            }

            SwapU32(osc + kOscMagicOffset, "oscillator magic");
            SwapU32(osc + kOscRateOffset, "oscillator rate");
            SwapU32(osc + kOscAttackOffset, "oscillator attack envelope offset");
            SwapU32(osc + kOscReleaseOffset, "oscillator release envelope offset");
            SwapU32(osc + kOscScaleOffset, "oscillator scale");
            SwapU32(osc + kOscVertexOffset, "oscillator vertex");
        }
    }

    void SwapProgramList(size_t payload)
    {
        const uint32_t programCount = ReadU32(payload, "program count");
        const size_t tableBase      = payload + kCountSize;

        ArrayBytes(tableBase, programCount, kOffsetSize, "program offset table");

        SwapU32(payload, "program count");

        for (uint32_t i = 0; i < programCount; ++i)
        {
            const size_t slot      = tableBase + static_cast<size_t>(i) * kOffsetSize;
            const uint32_t program = ReadU32(slot, "program offset");

            SwapU32(slot, "program offset");

            if (program == 0)
            {
                continue;
            }

            SwapProgram(program);
        }
    }

    void SwapProgram(size_t program)
    {
        if (!mVisitedPrograms.insert(program).second)
        {
            return;
        }

        const uint32_t magic = ReadU32(program, "program magic");

        if (magic == kInstMagic)
        {
            SwapInstrument(program);
        }
        else if (magic == kPercMagic)
        {
            SwapPercussion(program);
        }
        else
        {
            throw std::runtime_error(
                "IBNK program at offset " + HexOffset(program) + " has magic '" +
                TagToString(magic) + "' where 'Inst' or 'Perc' was expected");
        }
    }

    void SwapInstrument(size_t inst)
    {
        RequireRange(inst, kInstHeaderSize, "instrument header");

        SwapU32(inst, "instrument magic");

        size_t cursor = inst + kCountSize;

        const uint32_t oscCount = ReadU32(cursor, "instrument oscillator count");
        ArrayBytes(cursor + kCountSize, oscCount, kOffsetSize, "instrument oscillator index table");
        SwapU32(cursor, "instrument oscillator count");
        cursor += kCountSize;
        SwapIndexTable(cursor, oscCount, "instrument oscillator index");
        cursor += static_cast<size_t>(oscCount) * kOffsetSize;

        const uint32_t effectCount = ReadU32(cursor, "instrument effect count");
        ArrayBytes(cursor + kCountSize, effectCount, kOffsetSize, "instrument effect index table");
        SwapU32(cursor, "instrument effect count");
        cursor += kCountSize;
        SwapEffectIndexTable(cursor, effectCount, "instrument effect index");
        cursor += static_cast<size_t>(effectCount) * kOffsetSize;

        const uint32_t keyRegionCount = SwapCount(cursor, "instrument key region count");
        cursor += kCountSize;

        for (uint32_t i = 0; i < keyRegionCount; ++i)
        {
            cursor = SwapKeyRegion(cursor);
        }

        SwapU32(cursor, "instrument volume");
        SwapU32(cursor + sizeof(uint32_t), "instrument pitch");
    }

    size_t SwapKeyRegion(size_t keymap)
    {
        RequireRange(keymap, kKeymapHeaderSize, "key region header");

        const uint32_t velocityCount =
            ReadU32(keymap + kCountSize, "key region velocity region count");

        ArrayBytes(keymap + kKeymapHeaderSize, velocityCount, kVmapSize, "velocity region table");

        SwapU32(keymap, "key region high key");
        SwapU32(keymap + kCountSize, "key region velocity region count");

        return SwapVelocityRegions(keymap + kKeymapHeaderSize, velocityCount);
    }

    size_t SwapVelocityRegions(size_t vmap, uint32_t count)
    {
        for (uint32_t i = 0; i < count; ++i)
        {
            SwapU32(vmap + 0x00, "velocity region high velocity");
            SwapU32(vmap + 0x04, "velocity region wave id");
            SwapU32(vmap + 0x08, "velocity region volume");
            SwapU32(vmap + 0x0C, "velocity region pitch");
            vmap += kVmapSize;
        }

        return vmap;
    }

    void SwapPercussion(size_t perc)
    {
        RequireRange(perc, kPercHeaderSize, "percussion header");

        const uint32_t keyCount = ReadU32(perc + kPercCountOffset, "percussion key count");
        const size_t tableBase  = perc + kPercOffsetsOffset;

        ArrayBytes(tableBase, keyCount, kOffsetSize, "percussion key offset table");

        SwapU32(perc, "percussion magic");
        SwapU32(perc + kPercCountOffset, "percussion key count");

        for (uint32_t i = 0; i < keyCount; ++i)
        {
            const size_t slot   = tableBase + static_cast<size_t>(i) * kOffsetSize;
            const uint32_t pmap = ReadU32(slot, "percussion key offset");

            SwapU32(slot, "percussion key offset");

            if (pmap == 0)
            {
                continue;
            }

            SwapPercussionMap(pmap);
        }
    }

    void SwapPercussionMap(size_t pmap)
    {
        if (!mVisitedPercussionMaps.insert(pmap).second)
        {
            return;
        }

        RequireRange(pmap, kPmapHeaderSize, "percussion map header");

        const uint32_t magic = ReadU32(pmap, "percussion map magic");

        if (magic != kPmapMagic)
        {
            throw std::runtime_error(
                "IBNK percussion map at offset " + HexOffset(pmap) + " has magic '" +
                TagToString(magic) + "' where 'Pmap' was expected");
        }

        SwapU32(pmap, "percussion map magic");
        SwapU32(pmap + kPmapVolumeOffset, "percussion map volume");
        SwapU32(pmap + kPmapPitchOffset, "percussion map pitch");
        SwapU16(pmap + kPmapReleaseOffset, "percussion map release");

        size_t cursor = pmap + kPmapOscCountOffset;

        const uint32_t oscCount = ReadU32(cursor, "percussion map oscillator count");
        ArrayBytes(cursor + kCountSize, oscCount, kOffsetSize,
                   "percussion map oscillator index table");
        SwapU32(cursor, "percussion map oscillator count");
        cursor += kCountSize;
        SwapEffectIndexTable(cursor, oscCount, "percussion map effect index");
        cursor += static_cast<size_t>(oscCount) * kOffsetSize;

        const uint32_t velocityCount =
            ReadU32(cursor, "percussion map velocity region count");
        ArrayBytes(cursor + kCountSize, velocityCount, kVmapSize,
                   "percussion map velocity region table");
        SwapU32(cursor, "percussion map velocity region count");
        cursor += kCountSize;

        SwapVelocityRegions(cursor, velocityCount);
    }

    uint8_t* mData;
    size_t mSize;
    bool mBigEndian;
    std::unordered_set<size_t> mVisitedPrograms;
    std::unordered_set<size_t> mVisitedPercussionMaps;
    std::unordered_set<size_t> mVisitedEffects;
};

} // namespace

namespace gcesfa::formats {

void SwapIbnkInPlace(uint8_t* data, size_t size, bool dataIsBigEndian)
{
    if (data == nullptr)
    {
        throw std::runtime_error("IBNK swap called with a null data pointer");
    }

    IbnkSwapper(data, size, dataIsBigEndian).Run();
}

namespace {

constexpr size_t kInstMagicSize = 0x04;
constexpr size_t kKeymapWaveIdOffset = 0x0E;
constexpr size_t kKeymapVolumeOffset = 0x10;
constexpr size_t kKeymapPitchOffset = 0x14;
constexpr size_t kVmapWaveIdOffset = 0x06;
constexpr size_t kVmapVolumeOffset = 0x08;
constexpr size_t kVmapPitchOffset = 0x0C;
constexpr size_t kPmapPanOffset = 0x0C;

size_t FindChunkOffset(const uint8_t* data, size_t size, uint32_t tag)
{
    size_t position = kFileHeaderSize;
    while (position + kChunkHeaderSize <= size) {
        if (gcesfa::utils::ReadU32(data + position + kChunkTagOffset, true) == tag) {
            return position;
        }
        const uint32_t chunkSize = gcesfa::utils::ReadU32(data + position + kChunkSizeOffset, true);
        position = (position + kChunkStepBias + chunkSize) & kChunkAlignMask;
    }
    return size;
}

bool ParseInstrument(const uint8_t* data, size_t size, size_t offset,
                     gcesfa::formats::IbnkProgram& program)
{
    size_t position = offset + kInstMagicSize;
    if (position + kCountSize > size) {
        return false;
    }

    const uint32_t oscCount = gcesfa::utils::ReadU32(data + position, true);
    position += kCountSize;
    if (oscCount > (size - position) / kOffsetSize) {
        return false;
    }

    for (size_t i = 0; i < oscCount; ++i) {
        program.oscillators.push_back(gcesfa::utils::ReadU32(data + position, true));
        position += kOffsetSize;
    }
    if (position + kCountSize > size) return false;

    const uint32_t effectCount = gcesfa::utils::ReadU32(data + position, true);
    position += kCountSize + static_cast<size_t>(effectCount) * kOffsetSize;
    if (position + kCountSize > size) {
        return false;
    }

    const uint32_t regionCount = gcesfa::utils::ReadU32(data + position, true);
    position += kCountSize;
    if (regionCount > 0x100) {
        return false;
    }

    program.keyRegions.reserve(regionCount);
    for (uint32_t i = 0; i < regionCount; ++i) {
        if (position + kKeymapHeaderSize > size) {
            return false;
        }

        gcesfa::formats::IbnkKeyRegion region;
        region.highKey = data[position];
        const uint32_t velocityCount = gcesfa::utils::ReadU32(data + position + kCountSize, true);
        if (velocityCount > (size - position - kKeymapHeaderSize) / kVmapSize) return false;
        if (velocityCount) {
            region.velocityOffset = position + kKeymapHeaderSize;
            region.waveId = gcesfa::utils::ReadU16(data + position + kKeymapWaveIdOffset, true);
            region.volume = gcesfa::utils::ReadF32(data + position + kKeymapVolumeOffset, true);
            region.pitch = gcesfa::utils::ReadF32(data + position + kKeymapPitchOffset, true);
        }
        position += kKeymapHeaderSize + static_cast<size_t>(velocityCount) * kVmapSize;
        program.keyRegions.push_back(region);
    }

    if (position + 8 <= size) {
        const float volume = gcesfa::utils::ReadF32(data + position, true);
        const float pitch = gcesfa::utils::ReadF32(data + position + 4, true);
        for (auto& region : program.keyRegions) {
            region.volume *= volume;
            region.pitch *= pitch;
        }
    }
    return !program.keyRegions.empty();
}

bool ParsePercussion(const uint8_t* data, size_t size, size_t offset,
                     gcesfa::formats::IbnkProgram& program)
{
    size_t position = offset + kPercCountOffset;
    if (position + kCountSize > size) {
        return false;
    }

    const uint32_t count = gcesfa::utils::ReadU32(data + position, true);
    position += kCountSize;
    if (count > 0x80) {
        return false;
    }

    program.drums.assign(count, gcesfa::formats::IbnkDrum{});
    for (uint32_t i = 0; i < count; ++i) {
        if (position + kOffsetSize > size) {
            return false;
        }

        const uint32_t pmapOffset = gcesfa::utils::ReadU32(data + position, true);
        position += kOffsetSize;
        if (pmapOffset == 0 || pmapOffset > size || size - pmapOffset < kPmapHeaderSize ||
            gcesfa::utils::ReadU32(data + pmapOffset, true) != kPmapMagic) {
            continue;
        }

        size_t cursor = pmapOffset + kPmapOscCountOffset;
        if (cursor + kCountSize > size) {
            continue;
        }

        const uint32_t oscCount = gcesfa::utils::ReadU32(data + cursor, true);
        cursor += kCountSize + static_cast<size_t>(oscCount) * kOffsetSize;
        if (cursor + kCountSize > size) {
            continue;
        }

        const uint32_t velocityCount = gcesfa::utils::ReadU32(data + cursor, true);
        cursor += kCountSize;
        if (velocityCount == 0 || cursor + kVmapSize > size) {
            continue;
        }

        gcesfa::formats::IbnkDrum drum;
        drum.present = true;
        drum.velocityOffset = cursor;
        drum.mapOffset = pmapOffset;
        drum.waveId = gcesfa::utils::ReadU16(data + cursor + kVmapWaveIdOffset, true);
        drum.volume = gcesfa::utils::ReadF32(data + pmapOffset + kPmapVolumeOffset, true) *
                      gcesfa::utils::ReadF32(data + cursor + kVmapVolumeOffset, true);
        drum.pitch = gcesfa::utils::ReadF32(data + pmapOffset + kPmapPitchOffset, true) *
                      gcesfa::utils::ReadF32(data + cursor + kVmapPitchOffset, true);
        drum.pan = static_cast<float>(data[pmapOffset + kPmapPanOffset]) / 127.0f;
        drum.release = gcesfa::utils::ReadU16(data + pmapOffset + kPmapReleaseOffset, true);
        program.drums[i] = drum;
    }

    return true;
}

void ParseOscillators(gcesfa::formats::IbnkFile& file)
{
    const uint8_t* data = file.data.data();
    const size_t size = file.data.size();

    const size_t env = FindChunkOffset(data, size, kEnvtTag);
    if (env < size) {
        const size_t length = gcesfa::utils::ReadU32(data + env + kChunkSizeOffset, true);
        if (length > size - env - kChunkHeaderSize) return;
        file.envelopeOffset = env + kChunkHeaderSize;
        for (size_t i = 0; i + 6 <= length; i += 6) {
            const auto* point = data + env + kChunkHeaderSize + i;
            file.envelope.push_back({static_cast<int16_t>(gcesfa::utils::ReadU16(point, true)),
                                     static_cast<int16_t>(gcesfa::utils::ReadU16(point + 2, true)),
                                     static_cast<int16_t>(gcesfa::utils::ReadU16(point + 4, true))});
        }
    }

    const size_t osc = FindChunkOffset(data, size, kOsctTag);
    if (osc < size) {
        const size_t length = gcesfa::utils::ReadU32(data + osc + kChunkSizeOffset, true);
        if (length < kCountSize || length > size - osc - kChunkHeaderSize) return;
        file.oscillatorOffset = osc + kChunkHeaderSize + kCountSize;
        const auto* table = data + osc + kChunkHeaderSize;
        const size_t count = gcesfa::utils::ReadU32(table, true);
        if (count > (length - kCountSize) / kOscSize) return;
        for (size_t i = 0; i < count; ++i) {
            const auto* entry = table + kCountSize + i * kOscSize;
            file.oscillators.push_back({gcesfa::utils::ReadU32(entry, true), entry[4],
                                        gcesfa::utils::ReadF32(entry + kOscRateOffset, true),
                                        gcesfa::utils::ReadU32(entry + kOscAttackOffset, true),
                                        gcesfa::utils::ReadU32(entry + kOscReleaseOffset, true),
                                        gcesfa::utils::ReadF32(entry + kOscScaleOffset, true),
                                        gcesfa::utils::ReadF32(entry + kOscVertexOffset, true)});
        }
    }
}

void ParsePrograms(gcesfa::formats::IbnkFile& file)
{
    const uint8_t* data = file.data.data();
    const size_t size = file.data.size();

    ParseOscillators(file);
    const size_t list = FindChunkOffset(data, size, kListTag);
    if (list == size || list + kCountSize * 3 > size) {
        return;
    }

    const uint32_t count = gcesfa::utils::ReadU32(data + list + kCountSize * 2, true);
    if (count > 0x100 || (size - list - kCountSize * 3) / kOffsetSize < count) {
        return;
    }

    file.programTableOffset = list + kCountSize * 3;
    file.programs.resize(count);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t offset = gcesfa::utils::ReadU32(data + list + kCountSize * 3 + i * kOffsetSize, true);
        if (offset == 0 || offset > size || size - offset < kInstMagicSize) {
            continue;
        }

        const uint32_t magic = gcesfa::utils::ReadU32(data + offset, true);
        gcesfa::formats::IbnkProgram& program = file.programs[i];
        program.offset = offset;
        if (magic == kInstMagic) {
            if (!ParseInstrument(data, size, offset, program)) program = {};
        } else if (magic == kPercMagic) {
            program.percussion = true;
            if (!ParsePercussion(data, size, offset, program)) program = {};
        }
    }
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseIbnk(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto file = std::make_shared<gcesfa::formats::IbnkFile>();
    file->data.resize(meta.size);
    reader.Seek(0, esfa::stream::SeekOffsetType::Start);
    if (meta.size > 0) {
        reader.Read(reinterpret_cast<char*>(file->data.data()), static_cast<int32_t>(meta.size));
    }

    if (file->data.size() < kFileHeaderSize) {
        throw std::runtime_error("ParseIbnk: blob smaller than header");
    }

    const uint8_t* data = file->data.data();
    if (gcesfa::utils::ReadU32(data, true) != gcesfa::formats::kIbnkMagic) {
        throw std::runtime_error("ParseIbnk: bad magic, expected 'IBNK'");
    }

    file->header.magic = gcesfa::utils::ReadU32(data + kHeaderMagicOffset, true);
    file->header.size = gcesfa::utils::ReadU32(data + kHeaderSizeOffset, true);
    file->header.id = gcesfa::utils::ReadU32(data + kHeaderIdOffset, true);
    file->header.version = gcesfa::utils::ReadU32(data + kHeaderVersionOffset, true);
    std::memcpy(file->header.padding, data + 0x10, sizeof(file->header.padding));

    if (file->header.version != gcesfa::formats::kIbnkVersion) {
        throw std::runtime_error("ParseIbnk: unsupported bank version");
    }

    ParsePrograms(*file);
    return file;
}

void ExportIbnk(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto file = std::static_pointer_cast<gcesfa::formats::IbnkFile>(asset);
    std::vector<uint8_t> bytes = file->data;

    if (!bytes.empty() && writer.GetEndianness() == esfa::bit::Endianness::Big) {
        gcesfa::formats::SwapIbnkInPlace(bytes.data(), bytes.size(), true);
    }

    gcesfa::utils::WriteBytes(writer, bytes.data(), bytes.size());
}

} // namespace

void RegisterIbnk(esfa::interface::Registry& registry)
{
    registry.RegisterReader("ibnk", ParseIbnk);
    registry.RegisterWriter("ibnk", ExportIbnk);
}

} // namespace gcesfa::formats
