/**
 * @file baa.cpp
 *
 * Reader/writer for the .baa audio archive format.
 */

#include "gcesfa/formats/audio/baa.hpp"
#include "gcesfa/formats/audio/bst.hpp"
#include "gcesfa/formats/archives/rarc.hpp"
#include "gcesfa/formats/audio/ibnk.hpp"
#include "gcesfa/formats/audio/wsys.hpp"
#include "gcesfa/utils/writer_utils.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "gcesfa/utils/endian_utils.hpp"

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"

namespace {

using gcesfa::utils::MakeFourCC;
using gcesfa::utils::WriteBytes;

constexpr uint32_t kBaaMagic = MakeFourCC('A', 'A', '_', '<');
constexpr uint32_t kBaaTerminator = MakeFourCC('>', '_', 'A', 'A');

struct BaaCommandSpec {
    uint32_t tag;
    uint32_t argCount;
    bool byteArguments;
};

constexpr BaaCommandSpec kBaaCommandSpecs[] = {
    { MakeFourCC('w', 's', ' ', ' '), 3, false },
    { MakeFourCC('b', 'n', 'k', ' '), 2, false },
    { MakeFourCC('b', 'l', '_', '<'), 2, false },
    { MakeFourCC('>', '_', 'b', 'l'), 0, false },
    { MakeFourCC('b', 's', 'c', ' '), 2, false },
    { MakeFourCC('b', 's', 't', ' '), 2, false },
    { MakeFourCC('b', 's', 't', 'n'), 2, false },
    { MakeFourCC('b', 'm', 's', ' '), 3, false },
    { MakeFourCC('b', 'm', 's', 'a'), 1, false },
    { MakeFourCC('v', 'b', 'n', 'k'), 2, false },
    { MakeFourCC('d', 's', 'q', 'b'), 1, false },
    { MakeFourCC('b', 's', 'f', 't'), 1, false },
    { MakeFourCC('b', 'f', 'c', 'a'), 1, false },
    { MakeFourCC('s', 'e', 'c', 't'), 4, true  },
};

const BaaCommandSpec* FindCommandSpec(uint32_t tag)
{
    for (const auto& spec : kBaaCommandSpecs) {
        if (spec.tag == tag) {
            return &spec;
        }
    }
    return nullptr;
}

std::string TagToString(uint32_t tag)
{
    std::string out;
    for (int shift = 24; shift >= 0; shift -= 8) {
        const char ch = static_cast<char>((tag >> shift) & 0xFFu);
        out.push_back((ch >= 0x20 && ch < 0x7F) ? ch : '?');
    }
    return out;
}

uint32_t LoadBE32Raw(const uint8_t* p)
{
    return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

uint32_t LoadHost32Raw(const uint8_t* p)
{
    uint32_t value = 0;
    std::memcpy(&value, p, sizeof(value));
    return value;
}

void Swap16InPlace(uint8_t* p)
{
    const uint8_t tmp = p[0];
    p[0] = p[1];
    p[1] = tmp;
}

void SwapBaaPayload(gcesfa::formats::BaaFile& baa, bool dataIsBigEndian)
{
    const uint32_t payloadStart = baa.payloadOffset;
    const uint32_t payloadEnd = payloadStart + static_cast<uint32_t>(baa.payload.size());

    auto blob = [&](uint32_t offset, const char* what) -> uint8_t* {
        if (offset < payloadStart || offset >= payloadEnd) {
            throw std::runtime_error(
                std::string("ParseBaa: '") + what + "' blob offset " +
                std::to_string(offset) + " lies outside the payload");
        }
        return baa.payload.data() + (offset - payloadStart);
    };

    auto rest = [&](uint32_t offset) -> size_t {
        return static_cast<size_t>(payloadEnd - offset);
    };

    auto span = [&](uint32_t begin, uint32_t end, const char* what) -> size_t {
        if (end <= begin || end > payloadEnd) {
            throw std::runtime_error(
                std::string("ParseBaa: '") + what + "' blob spans " +
                std::to_string(begin) + ".." + std::to_string(end) +
                " which is not a valid range inside the payload");
        }
        return static_cast<size_t>(end - begin);
    };

    for (const auto& command : baa.commands) {
        switch (command.tag) {
        case MakeFourCC('b', 's', 't', ' '):
            gcesfa::formats::SwapBstInPlace(
                blob(command.args[0], "bst "),
                span(command.args[0], command.args[1], "bst "));
            break;

        case MakeFourCC('b', 's', 't', 'n'):
            gcesfa::formats::SwapBstnInPlace(
                blob(command.args[0], "bstn"),
                span(command.args[0], command.args[1], "bstn"));
            break;

        case MakeFourCC('b', 's', 'c', ' '):
            gcesfa::formats::SwapBscInPlace(
                blob(command.args[0], "bsc "),
                span(command.args[0], command.args[1], "bsc "));
            break;

        case MakeFourCC('w', 's', ' ', ' '):
            gcesfa::formats::SwapWsysInPlace(
                blob(command.args[1], "ws  "), rest(command.args[1]), dataIsBigEndian);
            break;

        case MakeFourCC('b', 'n', 'k', ' '):
            gcesfa::formats::SwapIbnkInPlace(
                blob(command.args[1], "bnk "), rest(command.args[1]), dataIsBigEndian);
            break;

        case MakeFourCC('b', 'f', 'c', 'a'): {
            uint8_t* const archive = blob(command.args[0], "bfca");
            const size_t available = rest(command.args[0]);

            if (available < 8) {
                throw std::runtime_error("ParseBaa: 'bfca' blob is smaller than a RARC header");
            }

            const size_t declared = dataIsBigEndian
                ? ((static_cast<size_t>(archive[4]) << 24) |
                   (static_cast<size_t>(archive[5]) << 16) |
                   (static_cast<size_t>(archive[6]) << 8) |
                    static_cast<size_t>(archive[7]))
                : (static_cast<size_t>(archive[4]) |
                   (static_cast<size_t>(archive[5]) << 8) |
                   (static_cast<size_t>(archive[6]) << 16) |
                   (static_cast<size_t>(archive[7]) << 24));

            if (declared < 8 || declared > available) {
                throw std::runtime_error(
                    "ParseBaa: 'bfca' RARC declares " + std::to_string(declared) +
                    " bytes but only " + std::to_string(available) + " are available");
            }

            gcesfa::formats::SwapBfcaInPlace(archive, declared, dataIsBigEndian);
            break;
        }

        default:
            break;
        }
    }
}

struct SubBankCandidate {
    uint32_t offset = 0;
    uint32_t id = 0;
    bool waveSystem = false;
};

void CollectSubBanks(gcesfa::formats::BaaFile& baa)
{
    const uint32_t payloadStart = baa.payloadOffset;
    const uint32_t payloadEnd = payloadStart + static_cast<uint32_t>(baa.payload.size());

    std::vector<SubBankCandidate> candidates;
    for (const auto& command : baa.commands) {
        const bool waveSystem = command.tag == MakeFourCC('w', 's', ' ', ' ');
        if (!waveSystem && command.tag != MakeFourCC('b', 'n', 'k', ' ')) {
            continue;
        }
        if (command.argCount < 2) {
            continue;
        }

        const uint32_t offset = command.args[1];
        if (offset < payloadStart || offset >= payloadEnd || payloadEnd - offset < 8) {
            continue;
        }

        const uint8_t* blob = baa.payload.data() + (offset - payloadStart);
        const bool matches = waveSystem ? (std::memcmp(blob, "WSYS", 4) == 0 ||
                                           std::memcmp(blob, "SYSW", 4) == 0)
                                        : (std::memcmp(blob, "IBNK", 4) == 0 ||
                                           std::memcmp(blob, "KNBI", 4) == 0);
        if (!matches) {
            continue;
        }

        const uint32_t declared = gcesfa::utils::ReadU32(blob + 4, true);
        if (declared < 8 || declared > payloadEnd - offset) {
            continue;
        }

        candidates.push_back({offset, command.args[0], waveSystem});
    }

    std::sort(candidates.begin(), candidates.end(),
              [](const SubBankCandidate& a, const SubBankCandidate& b) {
                  return a.offset < b.offset;
              });

    baa.subBanks.reserve(candidates.size());
    for (size_t i = 0; i < candidates.size(); ++i) {
        const uint32_t end = i + 1 < candidates.size() ? candidates[i + 1].offset : payloadEnd;

        gcesfa::formats::BaaSubBank bank;
        bank.waveSystem = candidates[i].waveSystem;
        bank.id = candidates[i].id;
        bank.offset = candidates[i].offset;
        bank.size = end - candidates[i].offset;
        baa.subBanks.push_back(bank);
    }
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseBaa(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    if (meta.size < 8) {
        throw std::runtime_error("ParseBaa: file smaller than header");
    }

    auto baa = std::make_shared<gcesfa::formats::BaaFile>();
    baa->magic = reader.ReadUInt32();

    if (baa->magic != kBaaMagic) {
        throw std::runtime_error(
            "ParseBaa: bad magic, expected 'AA_<', found '" + TagToString(baa->magic) + "'");
    }

    uint32_t position = 4;
    bool terminated = false;

    while (position + 4 <= meta.size) {
        const uint32_t tag = reader.ReadUInt32();
        const uint32_t tagOffset = position;
        position += 4;

        if (tag == kBaaTerminator) {
            baa->terminator = kBaaTerminator;
            terminated = true;
            break;
        }

        const BaaCommandSpec* spec = FindCommandSpec(tag);

        if (spec == nullptr) {
            throw std::runtime_error(
                "ParseBaa: unknown command '" + TagToString(tag) +
                "' at offset " + std::to_string(tagOffset));
        }

        const uint32_t argBytes = spec->byteArguments ? spec->argCount : spec->argCount * 4;

        if (position + argBytes > meta.size) {
            throw std::runtime_error(
                "ParseBaa: arguments of '" + TagToString(tag) + "' run past end of file");
        }

        gcesfa::formats::BaaCommand command;
        command.tag = spec->tag;
        command.argCount = spec->argCount;
        command.byteArguments = spec->byteArguments;

        for (uint32_t i = 0; i < spec->argCount; ++i) {
            if (spec->byteArguments) {
                command.byteArgs[i] = reader.ReadUByte();
            } else {
                command.args[i] = reader.ReadUInt32();
            }
        }

        position += argBytes;
        baa->commands.push_back(command);
    }

    if (!terminated) {
        throw std::runtime_error("ParseBaa: command stream ended without '>_AA'");
    }

    baa->payloadOffset = position;

    if (const uint32_t payloadSize = meta.size - position; payloadSize > 0) {
        baa->payload.resize(payloadSize);
        reader.Read(
            reinterpret_cast<char*>(baa->payload.data()),
            static_cast<int32_t>(payloadSize));
    }

    CollectSubBanks(*baa);
    return baa;
}

void ExportBaa(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto baa = std::static_pointer_cast<gcesfa::formats::BaaFile>(asset);
    gcesfa::formats::BaaFile exportCopy = *baa;

    if (writer.GetEndianness() != esfa::bit::Endianness::Big) {
        SwapBaaPayload(exportCopy, true);
    }

    writer.Write(exportCopy.magic);

    for (const auto& command : exportCopy.commands) {
        writer.Write(command.tag);

        for (uint32_t i = 0; i < command.argCount; ++i) {
            if (command.byteArguments) {
                writer.Write(command.byteArgs[i]);
            } else {
                writer.Write(command.args[i]);
            }
        }
    }

    writer.Write(exportCopy.terminator);

    WriteBytes(writer, exportCopy.payload.data(), exportCopy.payload.size());
}

} // namespace

namespace gcesfa::formats {

std::vector<uint8_t> BuildBnkContainer(const BaaFile& baa)
{
    std::vector<const BaaSubBank*> waveSystems;
    std::vector<const BaaSubBank*> instruments;
    for (const BaaSubBank& bank : baa.subBanks) {
        (bank.waveSystem ? waveSystems : instruments).push_back(&bank);
    }
    if (waveSystems.empty() || instruments.empty()) {
        return {};
    }

    const uint32_t payloadStart = baa.payloadOffset;

    const size_t waveTable = 0x10;
    const size_t instrumentTable = waveTable + waveSystems.size() * 8;
    std::vector<uint8_t> out(instrumentTable + instruments.size() * 8, 0);

    const auto putU32 = [&out](size_t offset, uint32_t value) {
        out[offset + 0] = static_cast<uint8_t>(value >> 24);
        out[offset + 1] = static_cast<uint8_t>(value >> 16);
        out[offset + 2] = static_cast<uint8_t>(value >> 8);
        out[offset + 3] = static_cast<uint8_t>(value);
    };

    putU32(0x00, static_cast<uint32_t>(waveTable));
    putU32(0x04, static_cast<uint32_t>(waveSystems.size()));
    putU32(0x08, static_cast<uint32_t>(instrumentTable));
    putU32(0x0C, static_cast<uint32_t>(instruments.size()));

    const auto append = [&](const BaaSubBank& bank, size_t table, size_t index) {
        const uint8_t* blob = baa.payload.data() + (bank.offset - payloadStart);

        putU32(table + index * 8, static_cast<uint32_t>(out.size()));
        putU32(table + index * 8 + 4, bank.size);
        out.insert(out.end(), blob, blob + bank.size);
    };

    for (size_t i = 0; i < waveSystems.size(); ++i) {
        append(*waveSystems[i], waveTable, i);
    }
    for (size_t i = 0; i < instruments.size(); ++i) {
        append(*instruments[i], instrumentTable, i);
    }

    return out;
}

void SwapBfcaInPlace(uint8_t* data, size_t size, bool dataIsBigEndian)
{
    constexpr size_t kHeader = 0x20;
    constexpr size_t kInfo = 0x20;
    constexpr size_t kFileStride = 0x14;
    constexpr size_t kFxLineConfigSize = 0x30;
    constexpr size_t kFxLineSingleSize = 0x18;

    if (size < kHeader + kInfo) {
        throw std::runtime_error("SwapBfcaInPlace: buffer smaller than RARC header");
    }

    const uint32_t magicBE = (static_cast<uint32_t>(data[0]) << 24) |
                             (static_cast<uint32_t>(data[1]) << 16) |
                             (static_cast<uint32_t>(data[2]) << 8) |
                             static_cast<uint32_t>(data[3]);
    const bool sourceIsBigEndianRarc = (magicBE == 0x52415243);

    gcesfa::formats::SwapRarcInPlace(data, size, dataIsBigEndian);

    if (dataIsBigEndian != sourceIsBigEndianRarc) {
        return;
    }

    const bool readBig = !dataIsBigEndian;
    auto readField = [readBig](const uint8_t* p) -> uint32_t {
        return readBig ? LoadBE32Raw(p) : LoadHost32Raw(p);
    };

    const uint32_t headerLength = readField(data + 0x08);
    if (static_cast<size_t>(headerLength) + kInfo > size) {
        throw std::runtime_error("SwapBfcaInPlace: info block out of bounds");
    }

    const uint8_t* info = data + headerLength;
    const uint32_t fileCount = readField(info + 0x08);
    const uint32_t fileEntryOffset = readField(info + 0x0C);
    const uint32_t fileDataOffset = readField(data + 0x0C);

    const size_t fileBase = static_cast<size_t>(headerLength) + fileEntryOffset;
    const size_t dataBase = static_cast<size_t>(headerLength) + fileDataOffset;

    if (fileBase + static_cast<size_t>(fileCount) * kFileStride > size) {
        throw std::runtime_error("SwapBfcaInPlace: file entry table out of bounds");
    }

    for (uint32_t i = 0; i < fileCount; ++i) {
        const size_t entry = fileBase + static_cast<size_t>(i) * kFileStride;
        const uint32_t flagsAndOffset = readField(data + entry + 0x04);
        const uint8_t typeFlags = static_cast<uint8_t>((flagsAndOffset >> 24) & 0xFF);
        const bool isDirectory = (typeFlags & 0x02) != 0;
        const bool isFile = (typeFlags & 0x01) != 0;
        if (isDirectory || !isFile) {
            continue;
        }

        const uint32_t childOffset = readField(data + entry + 0x08);
        const uint32_t childSize = readField(data + entry + 0x0C);
        if (childSize < kFxLineConfigSize) {
            continue;
        }

        const size_t childAbs = dataBase + childOffset;
        if (childAbs + kFxLineConfigSize > size) {
            throw std::runtime_error("SwapBfcaInPlace: reverb record out of bounds");
        }

        for (size_t half = 0; half < 2; ++half) {
            const size_t single = childAbs + half * kFxLineSingleSize;
            Swap16InPlace(data + single + 0x04);
            Swap16InPlace(data + single + 0x06);
            for (size_t k = 0; k < 8; ++k) {
                Swap16InPlace(data + single + 0x08 + k * sizeof(uint16_t));
            }
        }
    }
}

void RegisterBaa(esfa::interface::Registry& registry)
{
    registry.RegisterReader("baa", ParseBaa);
    registry.RegisterWriter("baa", ExportBaa);
}

} // namespace gcesfa::formats
