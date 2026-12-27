/**
 * @file wsys.cpp
 *
 * In-place byte swapper for the JSystem JAudio2 WSYS ("wave system") wave bank blob.
 *
 * References:
 *  - JSystem JAudio2 (JASWSParser.cpp, JASWSParser.h)
 */

#include "gcesfa/formats/audio/wsys.hpp"
#include "gcesfa/utils/endian_utils.hpp"
#include "gcesfa/utils/writer_utils.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/interface/registry.hpp"

#include <algorithm>
#include <any>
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

constexpr size_t kHeaderSize             = 0x18;
constexpr size_t kHeaderMagicOffset      = 0x00;
constexpr size_t kHeaderSizeOffset       = 0x04;
constexpr size_t kHeaderIdOffset         = 0x08;
constexpr size_t kHeaderWaveTableOffset  = 0x0C;
constexpr size_t kHeaderArchiveBankPtr   = 0x10;
constexpr size_t kHeaderCtrlGroupPtr     = 0x14;

constexpr size_t kArchiveBankHeaderSize  = 0x08;
constexpr size_t kArchiveBankMagic       = 0x00;
constexpr size_t kArchiveBankCount       = 0x04;
constexpr size_t kArchiveBankOffsets     = 0x08;

constexpr size_t kArchiveHeaderSize      = 0x74;
constexpr size_t kArchiveWaveCount       = 0x70;
constexpr size_t kArchiveWaveOffsets     = 0x74;

constexpr size_t kWaveSize               = 0x24;
constexpr size_t kWaveSampleRate         = 0x04;
constexpr size_t kWaveArchiveStart       = 0x08;
constexpr size_t kWaveArchiveEnd         = 0x0C;
constexpr size_t kWaveLoopFlags          = 0x10;
constexpr size_t kWaveLoopStartSample    = 0x14;
constexpr size_t kWaveLoopEndSample      = 0x18;
constexpr size_t kWaveSampleCount        = 0x1C;
constexpr size_t kWaveLastPredictor      = 0x20;
constexpr size_t kWavePenultPredictor    = 0x22;

constexpr size_t kCtrlGroupHeaderSize    = 0x0C;
constexpr size_t kCtrlGroupMagic         = 0x00;
constexpr size_t kCtrlGroupUnknown       = 0x04;
constexpr size_t kCtrlGroupCount         = 0x08;
constexpr size_t kCtrlGroupSceneOffsets  = 0x0C;

constexpr size_t kCtrlSceneSize          = 0x10;
constexpr size_t kCtrlSceneCtrlPtr       = 0x0C;

constexpr size_t kCtrlHeaderSize         = 0x08;
constexpr size_t kCtrlWaveCount          = 0x04;
constexpr size_t kCtrlWaveOffsets        = 0x08;

constexpr size_t kCtrlWaveSize           = 0x04;

constexpr size_t kOffsetSize             = 0x04;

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

class WsysSwapper
{
public:
    WsysSwapper(uint8_t* data, size_t size, bool dataIsBigEndian)
        : mData(data)
        , mSize(size)
        , mBigEndian(dataIsBigEndian)
    {
    }

    void Run()
    {
        RequireRange(0, kHeaderSize, "header");

        const uint32_t magic = ReadU32(kHeaderMagicOffset, "header magic");

        if (magic != gcesfa::formats::kWsysMagic)
        {
            throw std::runtime_error(
                "WSYS magic mismatch: expected 'WSYS', found '" + TagToString(magic) + "'");
        }

        const uint32_t archiveBankOffset = ReadU32(kHeaderArchiveBankPtr, "archive bank offset");
        const uint32_t ctrlGroupOffset   = ReadU32(kHeaderCtrlGroupPtr, "control group offset");

        SwapU32(kHeaderMagicOffset, "header magic");
        SwapU32(kHeaderSizeOffset, "header blob size");
        SwapU32(kHeaderIdOffset, "header wave system id");
        SwapU32(kHeaderWaveTableOffset, "header wave table size");
        SwapU32(kHeaderArchiveBankPtr, "archive bank offset");
        SwapU32(kHeaderCtrlGroupPtr, "control group offset");

        SwapWaveArchiveBank(archiveBankOffset);
        SwapCtrlGroup(ctrlGroupOffset);
    }

private:
    void RequireRange(size_t offset, size_t length, const char* what) const
    {
        if (offset > mSize || length > mSize - offset)
        {
            throw std::runtime_error(
                std::string("WSYS ") + what + " at offset " + HexOffset(offset) + " needs " +
                std::to_string(length) + " bytes but the blob is only " +
                std::to_string(mSize) + " bytes long");
        }
    }

    size_t ArrayBytes(size_t offset, uint32_t count, size_t stride, const char* what) const
    {
        if (offset > mSize)
        {
            throw std::runtime_error(
                std::string("WSYS ") + what + " starts at offset " + HexOffset(offset) +
                " which is past the end of the " + std::to_string(mSize) + " byte blob");
        }

        if (count > (mSize - offset) / stride)
        {
            throw std::runtime_error(
                std::string("WSYS ") + what + " at offset " + HexOffset(offset) + " declares " +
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

    void SwapWaveArchiveBank(size_t bank)
    {
        RequireRange(bank, kArchiveBankHeaderSize, "wave archive bank");

        const uint32_t archiveCount = ReadU32(bank + kArchiveBankCount, "wave archive count");
        const size_t offsetsBase    = bank + kArchiveBankOffsets;

        ArrayBytes(offsetsBase, archiveCount, kOffsetSize, "wave archive offset table");

        SwapU32(bank + kArchiveBankMagic, "wave archive bank magic");
        SwapU32(bank + kArchiveBankCount, "wave archive count");

        for (uint32_t i = 0; i < archiveCount; ++i)
        {
            const size_t slot        = offsetsBase + static_cast<size_t>(i) * kOffsetSize;
            const uint32_t archive   = ReadU32(slot, "wave archive offset");
            SwapU32(slot, "wave archive offset");
            SwapWaveArchive(archive);
        }
    }

    void SwapWaveArchive(size_t archive)
    {
        if (!mVisitedArchives.insert(archive).second)
        {
            return;
        }

        RequireRange(archive, kArchiveHeaderSize, "wave archive");

        const uint32_t waveCount = ReadU32(archive + kArchiveWaveCount, "wave count");
        const size_t offsetsBase = archive + kArchiveWaveOffsets;

        ArrayBytes(offsetsBase, waveCount, kOffsetSize, "wave offset table");

        SwapU32(archive + kArchiveWaveCount, "wave count");

        for (uint32_t i = 0; i < waveCount; ++i)
        {
            const size_t slot   = offsetsBase + static_cast<size_t>(i) * kOffsetSize;
            const uint32_t wave = ReadU32(slot, "wave offset");
            SwapU32(slot, "wave offset");
            SwapWave(wave);
        }
    }

    void SwapWave(size_t wave)
    {
        if (!mVisitedWaves.insert(wave).second)
        {
            return;
        }

        RequireRange(wave, kWaveSize, "wave entry");

        SwapU32(wave + kWaveSampleRate, "wave sample rate");
        SwapU32(wave + kWaveArchiveStart, "wave archive start offset");
        SwapU32(wave + kWaveArchiveEnd, "wave archive end offset");
        SwapU32(wave + kWaveLoopFlags, "wave loop flags");
        SwapU32(wave + kWaveLoopStartSample, "wave loop start sample");
        SwapU32(wave + kWaveLoopEndSample, "wave loop end sample");
        SwapU32(wave + kWaveSampleCount, "wave sample count");
        SwapU16(wave + kWaveLastPredictor, "wave last sample predictor");
        SwapU16(wave + kWavePenultPredictor, "wave penultimate sample predictor");
    }

    void SwapCtrlGroup(size_t group)
    {
        RequireRange(group, kCtrlGroupHeaderSize, "control group");

        const uint32_t groupCount = ReadU32(group + kCtrlGroupCount, "control group count");
        const size_t offsetsBase  = group + kCtrlGroupSceneOffsets;

        ArrayBytes(offsetsBase, groupCount, kOffsetSize, "control scene offset table");

        SwapU32(group + kCtrlGroupMagic, "control group magic");
        SwapU32(group + kCtrlGroupUnknown, "control group unknown word");
        SwapU32(group + kCtrlGroupCount, "control group count");

        for (uint32_t i = 0; i < groupCount; ++i)
        {
            const size_t slot    = offsetsBase + static_cast<size_t>(i) * kOffsetSize;
            const uint32_t scene = ReadU32(slot, "control scene offset");
            SwapU32(slot, "control scene offset");
            SwapCtrlScene(scene);
        }
    }

    void SwapCtrlScene(size_t scene)
    {
        if (!mVisitedScenes.insert(scene).second)
        {
            return;
        }

        RequireRange(scene, kCtrlSceneSize, "control scene");

        const uint32_t ctrl = ReadU32(scene + kCtrlSceneCtrlPtr, "control offset");
        SwapU32(scene + kCtrlSceneCtrlPtr, "control offset");
        SwapCtrl(ctrl);
    }

    void SwapCtrl(size_t ctrl)
    {
        if (!mVisitedCtrls.insert(ctrl).second)
        {
            return;
        }

        RequireRange(ctrl, kCtrlHeaderSize, "control");

        const uint32_t waveCount = ReadU32(ctrl + kCtrlWaveCount, "control wave count");
        const size_t offsetsBase = ctrl + kCtrlWaveOffsets;

        ArrayBytes(offsetsBase, waveCount, kOffsetSize, "control wave offset table");

        SwapU32(ctrl + kCtrlWaveCount, "control wave count");

        for (uint32_t i = 0; i < waveCount; ++i)
        {
            const size_t slot        = offsetsBase + static_cast<size_t>(i) * kOffsetSize;
            const uint32_t ctrlWave  = ReadU32(slot, "control wave offset");
            SwapU32(slot, "control wave offset");
            SwapCtrlWave(ctrlWave);
        }
    }

    void SwapCtrlWave(size_t ctrlWave)
    {
        if (!mVisitedCtrlWaves.insert(ctrlWave).second)
        {
            return;
        }

        RequireRange(ctrlWave, kCtrlWaveSize, "control wave entry");

        SwapU32(ctrlWave, "control wave entry");
    }

    uint8_t* mData;
    size_t mSize;
    bool mBigEndian;
    std::unordered_set<size_t> mVisitedArchives;
    std::unordered_set<size_t> mVisitedWaves;
    std::unordered_set<size_t> mVisitedScenes;
    std::unordered_set<size_t> mVisitedCtrls;
    std::unordered_set<size_t> mVisitedCtrlWaves;
};

} // namespace

namespace gcesfa::formats {

void SwapWsysInPlace(uint8_t* data, size_t size, bool dataIsBigEndian)
{
    if (data == nullptr)
    {
        throw std::runtime_error("WSYS swap called with a null data pointer");
    }

    WsysSwapper(data, size, dataIsBigEndian).Run();
}

namespace {

constexpr uint32_t kWinfMagic = 0x57494E46u;
constexpr uint32_t kWbctMagic = 0x57424354u;

std::string ReadArchiveName(const uint8_t* data, size_t archiveOffset)
{
    const uint8_t* name = data + archiveOffset;
    size_t length = 0;
    while (length < 0x70 && name[length] != 0) {
        ++length;
    }
    return std::string(reinterpret_cast<const char*>(name), length);
}

void ParseArchive(const uint8_t* data, size_t size, uint32_t archiveOffset,
                  gcesfa::formats::WsysArchive& archive)
{
    if (archiveOffset > size || size - archiveOffset < kArchiveHeaderSize) {
        return;
    }

    archive.name = ReadArchiveName(data, archiveOffset);
    archive.nameOffset = archiveOffset;
    archive.waveCountOffset = archiveOffset + kArchiveWaveCount;

    const uint32_t waveCount = gcesfa::utils::ReadBE32(data + archiveOffset + kArchiveWaveCount);
    const size_t offsetsBase = archiveOffset + kArchiveWaveOffsets;
    if (waveCount > UINT16_MAX || offsetsBase > size || (size - offsetsBase) / kOffsetSize < waveCount) {
        return;
    }

    archive.waves.reserve(waveCount);
    for (uint32_t i = 0; i < waveCount; ++i) {
        const uint32_t waveOffset = gcesfa::utils::ReadBE32(data + offsetsBase + i * kOffsetSize);
        if (waveOffset > size || size - waveOffset < kWaveSize) {
            continue;
        }

        const uint8_t* wave = data + waveOffset;
        gcesfa::formats::WsysWave record;
        record.offset = waveOffset;
        record.unknown00 = wave[0x00];
        record.format = wave[0x01];
        record.baseKey = wave[0x02];
        record.padding = wave[0x03];
        record.sampleRate = gcesfa::utils::ReadBEFloat(wave + kWaveSampleRate);
        record.awStart = gcesfa::utils::ReadBE32(wave + kWaveArchiveStart);
        record.awEnd = gcesfa::utils::ReadBE32(wave + kWaveArchiveEnd);
        record.loopFlags = gcesfa::utils::ReadBE32(wave + kWaveLoopFlags);
        record.loopStart = gcesfa::utils::ReadBE32(wave + kWaveLoopStartSample);
        record.loopEnd = gcesfa::utils::ReadBE32(wave + kWaveLoopEndSample);
        record.sampleCount = gcesfa::utils::ReadBE32(wave + kWaveSampleCount);
        record.lastPredictor = static_cast<int16_t>(
            gcesfa::utils::ReadBE16(wave + kWaveLastPredictor));
        record.penultimatePredictor = static_cast<int16_t>(
            gcesfa::utils::ReadBE16(wave + kWavePenultPredictor));
        archive.waves.push_back(record);
    }
}

void ParseControlGroup(gcesfa::formats::WsysFile& file)
{
    const uint8_t* data = file.data.data();
    const size_t size = file.data.size();
    const uint32_t groupOffset = file.header.ctrlGroupOffset;

    if (groupOffset > size || size - groupOffset < kCtrlGroupHeaderSize) {
        return;
    }
    if (gcesfa::utils::ReadBE32(data + groupOffset + kCtrlGroupMagic) != kWbctMagic) {
        return;
    }

    const uint32_t groupCount = gcesfa::utils::ReadBE32(data + groupOffset + kCtrlGroupCount);
    const size_t sceneOffsets = groupOffset + kCtrlGroupSceneOffsets;
    if (groupCount > 0x1000 || sceneOffsets > size ||
        (size - sceneOffsets) / kOffsetSize < groupCount) {
        return;
    }

    for (uint32_t group = 0; group < groupCount && group < file.archives.size(); ++group) {
        const uint32_t sceneOffset =
            gcesfa::utils::ReadBE32(data + sceneOffsets + group * kOffsetSize);
        if (sceneOffset > size || size - sceneOffset < kCtrlSceneSize) {
            continue;
        }

        const uint32_t ctrlOffset =
            gcesfa::utils::ReadBE32(data + sceneOffset + kCtrlSceneCtrlPtr);
        if (ctrlOffset > size || size - ctrlOffset < kCtrlHeaderSize) {
            continue;
        }

        file.archives[group].ctrlWaveCountOffset = ctrlOffset + kCtrlWaveCount;

        const uint32_t ctrlWaveCount =
            gcesfa::utils::ReadBE32(data + ctrlOffset + kCtrlWaveCount);
        const size_t ctrlWaves = ctrlOffset + kCtrlWaveOffsets;
        if (ctrlWaveCount > UINT16_MAX || ctrlWaves > size ||
            (size - ctrlWaves) / kOffsetSize < ctrlWaveCount) {
            continue;
        }

        const size_t recordCount =
            std::min<size_t>(ctrlWaveCount, file.archives[group].waves.size());
        for (size_t i = 0; i < recordCount; ++i) {
            const uint32_t waveOffset =
                gcesfa::utils::ReadBE32(data + ctrlWaves + i * kOffsetSize);
            if (waveOffset > size || size - waveOffset < kCtrlWaveSize) {
                continue;
            }

            gcesfa::formats::WsysControlWave mapping;
            mapping.id = gcesfa::utils::ReadBE32(data + waveOffset) & 0xFFFFu;
            mapping.archive = static_cast<uint16_t>(group);
            mapping.record = static_cast<uint16_t>(i);
            file.controlWaves.push_back(mapping);
        }
    }
}

void ParseWsysData(gcesfa::formats::WsysFile& file)
{
    const uint8_t* data = file.data.data();
    const size_t size = file.data.size();

    file.header.magic = gcesfa::utils::ReadBE32(data + kHeaderMagicOffset);
    file.header.size = gcesfa::utils::ReadBE32(data + kHeaderSizeOffset);
    file.header.id = gcesfa::utils::ReadBE32(data + kHeaderIdOffset);
    file.header.waveTableSize = gcesfa::utils::ReadBE32(data + kHeaderWaveTableOffset);
    file.header.archiveBankOffset = gcesfa::utils::ReadBE32(data + kHeaderArchiveBankPtr);
    file.header.ctrlGroupOffset = gcesfa::utils::ReadBE32(data + kHeaderCtrlGroupPtr);

    const uint32_t bankOffset = file.header.archiveBankOffset;
    if (bankOffset <= size && size - bankOffset >= kArchiveBankHeaderSize &&
        gcesfa::utils::ReadBE32(data + bankOffset + kArchiveBankMagic) == kWinfMagic) {
        const uint32_t archiveCount =
            gcesfa::utils::ReadBE32(data + bankOffset + kArchiveBankCount);
        const size_t offsetsBase = bankOffset + kArchiveBankOffsets;
        if (archiveCount <= 0x1000 && offsetsBase <= size &&
            (size - offsetsBase) / kOffsetSize >= archiveCount) {
            file.archives.reserve(archiveCount);
            for (uint32_t i = 0; i < archiveCount; ++i) {
                gcesfa::formats::WsysArchive archive;
                const uint32_t archiveOffset =
                    gcesfa::utils::ReadBE32(data + offsetsBase + i * kOffsetSize);
                ParseArchive(data, size, archiveOffset, archive);
                file.archives.push_back(std::move(archive));
            }
        }
    }

    ParseControlGroup(file);
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseWsys(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    auto file = std::make_shared<gcesfa::formats::WsysFile>();
    file->data.resize(meta.size);
    reader.Seek(0, esfa::stream::SeekOffsetType::Start);
    if (meta.size > 0) {
        reader.Read(reinterpret_cast<char*>(file->data.data()), static_cast<int32_t>(meta.size));
    }

    if (file->data.size() < kHeaderSize) {
        throw std::runtime_error("ParseWsys: blob smaller than header");
    }

    if (gcesfa::utils::ReadBE32(file->data.data()) != gcesfa::formats::kWsysMagic) {
        throw std::runtime_error("ParseWsys: bad magic, expected 'WSYS'");
    }

    ParseWsysData(*file);
    return file;
}

void WriteZeros(esfa::binary::Writer& writer, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        writer.Write(static_cast<uint8_t>(0));
    }
}

void ExportWsys(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto file = std::static_pointer_cast<gcesfa::formats::WsysFile>(asset);
    if (file->data.empty() && !file->archives.empty()) {
        const auto& archive = file->archives.front();
        const uint32_t waveCount = static_cast<uint32_t>(archive.waves.size());
        const uint32_t archiveBankOffset = 0x20u;
        const uint32_t archiveOffset = archiveBankOffset + 0x0Cu;
        const uint32_t waveRecordsOffset = archiveOffset + 0x74u + waveCount * 4u;
        const uint32_t ctrlGroupOffset = (waveRecordsOffset + waveCount * 0x24u + 3u) & ~3u;
        const uint32_t sceneOffset = ctrlGroupOffset + 0x10u;
        const uint32_t cdfOffset = sceneOffset + 0x10u;
        const uint32_t ctrlWaveBase = cdfOffset + 0x08u + waveCount * 4u;
        const uint32_t wsysSize = gcesfa::utils::Align32(ctrlWaveBase + waveCount * 4u);

        gcesfa::utils::WriteBytes(writer, "WSYS", 4);
        writer.Write(wsysSize);
        writer.Write(file->header.id);
        writer.Write(std::max(file->header.waveTableSize, waveCount));
        writer.Write(archiveBankOffset);
        writer.Write(ctrlGroupOffset);
        WriteZeros(writer, archiveBankOffset - 0x18u);

        gcesfa::utils::WriteBytes(writer, "WINF", 4);
        writer.Write(static_cast<uint32_t>(1));
        writer.Write(archiveOffset);

        char nameBuffer[0x70] = {};
        const size_t nameLength = std::min<size_t>(archive.name.size(), sizeof(nameBuffer) - 1);
        if (nameLength > 0) std::memcpy(nameBuffer, archive.name.data(), nameLength);
        writer.Write(nameBuffer, sizeof(nameBuffer));
        writer.Write(waveCount);
        for (uint32_t waveIndex = 0; waveIndex < waveCount; ++waveIndex) {
            writer.Write(waveRecordsOffset + waveIndex * 0x24u);
        }

        for (const auto& wave : archive.waves) {
            writer.Write(wave.unknown00);
            writer.Write(wave.format);
            writer.Write(wave.baseKey);
            writer.Write(wave.padding);
            writer.Write(wave.sampleRate);
            writer.Write(wave.awStart);
            writer.Write(wave.awEnd);
            writer.Write(wave.loopFlags);
            writer.Write(wave.loopStart);
            writer.Write(wave.loopEnd);
            writer.Write(wave.sampleCount);
            writer.Write(static_cast<uint16_t>(wave.lastPredictor));
            writer.Write(static_cast<uint16_t>(wave.penultimatePredictor));
        }
        WriteZeros(writer, ctrlGroupOffset - (waveRecordsOffset + waveCount * 0x24u));

        gcesfa::utils::WriteBytes(writer, "WBCT", 4);
        writer.Write(static_cast<uint32_t>(0));
        writer.Write(static_cast<uint32_t>(1));
        writer.Write(sceneOffset);

        gcesfa::utils::WriteBytes(writer, "SCNE", 4);
        writer.Write(static_cast<uint32_t>(0));
        writer.Write(static_cast<uint32_t>(0));
        writer.Write(cdfOffset);

        gcesfa::utils::WriteBytes(writer, "C-DF", 4);
        writer.Write(waveCount);
        for (uint32_t waveIndex = 0; waveIndex < waveCount; ++waveIndex) {
            writer.Write(ctrlWaveBase + waveIndex * 4u);
        }
        for (uint32_t waveIndex = 0; waveIndex < waveCount; ++waveIndex) {
            const uint16_t waveId = (waveIndex < file->controlWaves.size())
                ? static_cast<uint16_t>(file->controlWaves[waveIndex].id)
                : static_cast<uint16_t>(waveIndex);
            writer.Write(static_cast<uint32_t>(waveId));
        }
        WriteZeros(writer, wsysSize - (ctrlWaveBase + waveCount * 4u));
        return;
    }

    std::vector<uint8_t> bytes = file->data;

    if (!bytes.empty() && writer.GetEndianness() == esfa::bit::Endianness::Big) {
        gcesfa::formats::SwapWsysInPlace(bytes.data(), bytes.size(), true);
    }

    gcesfa::utils::WriteBytes(writer, bytes.data(), bytes.size());
}

} // namespace

const WsysControlWave* WsysFile::FindControlWave(uint32_t id) const
{
    for (auto it = controlWaves.rbegin(); it != controlWaves.rend(); ++it) {
        if (it->id == id) {
            return &*it;
        }
    }
    return nullptr;
}

void RegisterWsys(esfa::interface::Registry& registry)
{
    registry.RegisterReader("wsys", ParseWsys);
    registry.RegisterWriter("wsys", ExportWsys);
}

} // namespace gcesfa::formats
