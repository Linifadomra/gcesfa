/**
 * @file bmg.cpp
 *
 * Parser and Serializer for Nintendo BMG (.bmg) message text files.
 *
 * References:
 *  - https://wiki.cloudmodding.com/zgcn/BMG
 *  - https://github.com/LagoLunatic/GCFT
 *  - JSystem JMessage specification (JMessage, JMSMesgEntry_c, dMsgFlow_c)
 */

#include <cstring>
#include <memory>
#include <utility>
#include <vector>

#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "gcesfa/formats/j2d/bmg.hpp"
#include "gcesfa/utils/error_utils.hpp"
#include "gcesfa/utils/writer_utils.hpp"

namespace {

using gcesfa::utils::WriteFourCC;
using gcesfa::utils::WriteBytes;


std::shared_ptr<esfa::interface::ParsedAsset> ParseBmg(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    const bool inputBigEndian = reader.GetEndianness() == esfa::bit::Endianness::Big;

    auto bmg = std::make_shared<gcesfa::formats::BmgFile>();

    uint32_t currentOffset = 0;

    // 1. Read BMG Header (32 bytes)
    const uint32_t magicHi = reader.ReadUInt32();
    const uint32_t magicLo = reader.ReadUInt32();
    bmg->header.magic = (static_cast<uint64_t>(magicHi) << 32) | magicLo;
    bmg->header.fileSize = reader.ReadUInt32();
    bmg->header.sectionNum = reader.ReadUInt32();
    bmg->header.encoding = reader.ReadUByte();
    reader.Read(reinterpret_cast<char*>(bmg->header.padding), 15);
    currentOffset += 32;

    if (bmg->header.magic != 0x4D455347626D6731ULL) { // 'MESGbmg1'
        uint32_t high = static_cast<uint32_t>(bmg->header.magic >> 32);
        uint32_t low = static_cast<uint32_t>(bmg->header.magic & 0xFFFFFFFFULL);
        throw std::runtime_error("ParseBmg: Invalid signature, expected 'MESGbmg1', got " +
                                 gcesfa::utils::FormatFourCC(high) + " " +
                                 gcesfa::utils::FormatFourCC(low));
    }

    auto safeRead = [&](void* dst, size_t len) {
        if (len == 0 || dst == nullptr) return;
        size_t toRead = (currentOffset + len <= meta.size) ? len : (meta.size > currentOffset ? (meta.size - currentOffset) : 0);
        if (toRead > 0) {
            reader.Read(reinterpret_cast<char*>(dst), static_cast<int32_t>(toRead));
            currentOffset += static_cast<uint32_t>(toRead);
        }
    };

    // 2. Read each section
    for (uint32_t s = 0; s < bmg->header.sectionNum; ++s) {
        uint32_t tag = reader.ReadUInt32();
        uint32_t size = reader.ReadUInt32();
        currentOffset += 8;

        char tagStr[5] = {0};
        tagStr[0] = static_cast<char>((tag >> 24) & 0xFF);
        tagStr[1] = static_cast<char>((tag >> 16) & 0xFF);
        tagStr[2] = static_cast<char>((tag >> 8) & 0xFF);
        tagStr[3] = static_cast<char>(tag & 0xFF);
        // printf("Section %s: size=%u, currentOffset=%u, meta.size=%u\n", tagStr, size, currentOffset, meta.size);

        gcesfa::formats::BmgBlockItem item;
        item.tag = tag;

        switch (tag) {
        case 0x494E4631: { // 'INF1'
            item.kind = gcesfa::formats::BmgBlockKind::Inf1;
            item.inf1.tag = tag;
            item.inf1.size = size;
            item.inf1.entryNum = reader.ReadUInt16();
            item.inf1.entrySize = reader.ReadUInt16();
            item.inf1.padding = reader.ReadUInt32();
            currentOffset += 8;

            item.inf1.entries.resize(item.inf1.entryNum);
            for (uint32_t i = 0; i < item.inf1.entryNum; ++i) {
                auto& e = item.inf1.entries[i];
                e.stringOffset = reader.ReadUInt32();
                currentOffset += 4;

                if (item.inf1.entrySize == 20) {
                    e.messageId = reader.ReadUInt16();
                    e.eventLabelId = reader.ReadUInt16();
                    e.seSpeaker = reader.ReadUByte();
                    e.fukiKind = reader.ReadUByte();
                    e.outputType = reader.ReadUByte();
                    e.fukiPosType = reader.ReadUByte();
                    e.subMsgIndex = reader.ReadUByte();
                    e.arrange = reader.ReadUByte();
                    e.seMood = reader.ReadUByte();
                    e.cameraId = reader.ReadUByte();
                    e.baseAnmId = reader.ReadUByte();
                    e.faceAnmId = reader.ReadUByte();
                    e.boxLineCount = reader.ReadUInt16();
                    currentOffset += 16;
                } else if (item.inf1.entrySize == 8) {
                    e.unitSingular = reader.ReadUInt16();
                    e.unitPlural = reader.ReadUInt16();
                    currentOffset += 4;
                } else if (item.inf1.entrySize > 4) {
                    uint32_t extraBytes = item.inf1.entrySize - 4;
                    e.extra.resize(extraBytes);
                    safeRead(e.extra.data(), extraBytes);
                    if (inputBigEndian && extraBytes >= 2) {
                        std::swap(e.extra[0], e.extra[1]);
                    }
                }
            }

            uint32_t payloadRead = 16 + item.inf1.entryNum * item.inf1.entrySize;
            if (size > payloadRead) {
                uint32_t padBytes = size - payloadRead;
                item.inf1.extraPadding.resize(padBytes);
                safeRead(item.inf1.extraPadding.data(), padBytes);
            }
            break;
        }

        case 0x44415431: { // 'DAT1'
            item.kind = gcesfa::formats::BmgBlockKind::Dat1;
            item.dat1.tag = tag;
            item.dat1.size = size;
            if (size > 8) {
                item.dat1.data.resize(size - 8);
                safeRead(item.dat1.data.data(), item.dat1.data.size());
                if (bmg->header.encoding == 2 && inputBigEndian) { /* 2 = UTF16BE */
                    for (size_t k = 0; k + 1 < item.dat1.data.size(); k += 2) {
                        std::swap(item.dat1.data[k], item.dat1.data[k + 1]);
                    }
                }
            }
            break;
        }

        case 0x53545231: { // 'STR1'
            item.kind = gcesfa::formats::BmgBlockKind::Str1;
            item.str1.tag = tag;
            item.str1.size = size;
            if (size > 8) {
                item.str1.data.resize(size - 8);
                safeRead(item.str1.data.data(), item.str1.data.size());
            }
            break;
        }

        case 0x4D494431: { // 'MID1'
            item.kind = gcesfa::formats::BmgBlockKind::Mid1;
            item.mid1.tag = tag;
            item.mid1.size = size;
            item.mid1.entryNum = reader.ReadUInt16();
            item.mid1.format = reader.ReadUByte();
            item.mid1.padding = reader.ReadUByte();
            item.mid1.reserved = reader.ReadUInt32();
            currentOffset += 8;

            item.mid1.messageIDs.resize(item.mid1.entryNum);
            for (uint32_t i = 0; i < item.mid1.entryNum; ++i) {
                item.mid1.messageIDs[i] = reader.ReadUInt32();
                currentOffset += 4;
            }

            uint32_t payloadRead = 16 + item.mid1.entryNum * 4;
            if (size > payloadRead) {
                uint32_t padBytes = size - payloadRead;
                item.mid1.extraPadding.resize(padBytes);
                safeRead(item.mid1.extraPadding.data(), padBytes);
            }
            break;
        }

        case 0x464C5731: { // 'FLW1'
            item.kind = gcesfa::formats::BmgBlockKind::Flw1;
            item.flw1.tag = tag;
            item.flw1.size = size;
            item.flw1.nodeNum = reader.ReadUInt16();
            item.flw1.branchNum = reader.ReadUInt16();
            item.flw1.padding = reader.ReadUInt32();
            currentOffset += 8;

            item.flw1.nodes.resize(item.flw1.nodeNum);
            for (uint32_t i = 0; i < item.flw1.nodeNum; ++i) {
                auto& n = item.flw1.nodes[i];
                n.type = reader.ReadUByte();
                n.field01 = reader.ReadUByte();
                n.msgIndex = reader.ReadUInt16();

                if (n.type == static_cast<uint8_t>(gcesfa::formats::BmgFlowNodeType::Event)) {
                    const uint32_t unionValue = reader.ReadUInt32();
                    n.nextNodeIndex = static_cast<uint16_t>(unionValue >> 16);
                    n.param = static_cast<uint16_t>(unionValue & 0xFFFF);
                } else {
                    n.nextNodeIndex = reader.ReadUInt16();
                    n.param = reader.ReadUInt16();
                }
                currentOffset += 8;
            }

            item.flw1.branches.resize(item.flw1.branchNum);
            for (uint32_t i = 0; i < item.flw1.branchNum; ++i) {
                item.flw1.branches[i] = reader.ReadUInt16();
                currentOffset += 2;
            }

            uint32_t payloadRead = 16 + item.flw1.nodeNum * 8 + item.flw1.branchNum * 2;
            if (size > payloadRead) {
                uint32_t padBytes = size - payloadRead;
                item.flw1.extraPadding.resize(padBytes);
                safeRead(item.flw1.extraPadding.data(), padBytes);
            }
            break;
        }

        case 0x464C4931: { // 'FLI1'
            item.kind = gcesfa::formats::BmgBlockKind::Fli1;
            item.fli1.tag = tag;
            item.fli1.size = size;
            item.fli1.entryNum = reader.ReadUInt16();
            item.fli1.entrySize = reader.ReadUByte();
            item.fli1.padding = reader.ReadUByte();
            item.fli1.reserved = reader.ReadUInt32();
            currentOffset += 8;

            uint32_t payloadRead = 16;

            if (item.fli1.entrySize == 8) {
                item.fli1.entries.resize(item.fli1.entryNum);
                for (uint32_t i = 0; i < item.fli1.entryNum; ++i) {
                    auto& e = item.fli1.entries[i];
                    e.labelId = reader.ReadUInt32();
                    e.nodeIndex = reader.ReadUInt16();
                    e.padding = reader.ReadUInt16();
                    currentOffset += 8;
                }
                payloadRead += item.fli1.entryNum * 8;
            }

            if (size > payloadRead) {
                item.fli1.data.resize(size - payloadRead);
                safeRead(item.fli1.data.data(), item.fli1.data.size());
            }
            break;
        }

        default: {
            item.kind = gcesfa::formats::BmgBlockKind::Generic;
            item.generic.tag = tag;
            item.generic.size = size;
            if (size > 8) {
                item.generic.data.resize(size - 8);
                safeRead(item.generic.data.data(), item.generic.data.size());
            }
            break;
        }
        }

        bmg->blocks.push_back(std::move(item));
    }

    return bmg;
}


void ExportBmg(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto bmg = std::static_pointer_cast<gcesfa::formats::BmgFile>(asset);

    // 1. Calculate File Size aligned to 32 bytes
    uint32_t totalFileSize = 32;
    for (const auto& item : bmg->blocks) {
        switch (item.kind) {
        case gcesfa::formats::BmgBlockKind::Inf1: totalFileSize += item.inf1.size; break;
        case gcesfa::formats::BmgBlockKind::Dat1: totalFileSize += item.dat1.size; break;
        case gcesfa::formats::BmgBlockKind::Str1: totalFileSize += item.str1.size; break;
        case gcesfa::formats::BmgBlockKind::Mid1: totalFileSize += item.mid1.size; break;
        case gcesfa::formats::BmgBlockKind::Flw1: totalFileSize += item.flw1.size; break;
        case gcesfa::formats::BmgBlockKind::Fli1: totalFileSize += item.fli1.size; break;
        case gcesfa::formats::BmgBlockKind::Generic: totalFileSize += item.generic.size; break;
        }
    }
    while (totalFileSize % 32 != 0) {
        totalFileSize++;
    }

    // 2. Write BMG Header
    WriteFourCC(writer, static_cast<uint32_t>(bmg->header.magic >> 32));
    WriteFourCC(writer, static_cast<uint32_t>(bmg->header.magic & 0xFFFFFFFFULL));
    writer.Write(totalFileSize);
    writer.Write(static_cast<uint32_t>(bmg->blocks.size()));
    writer.Write(bmg->header.encoding);
    WriteBytes(writer, bmg->header.padding, 15);

    // 3. Write each section
    for (const auto& item : bmg->blocks) {
        switch (item.kind) {
        case gcesfa::formats::BmgBlockKind::Inf1: {
            WriteFourCC(writer, item.inf1.tag);
            writer.Write(item.inf1.size);
            writer.Write(item.inf1.entryNum);
            writer.Write(item.inf1.entrySize);
            writer.Write(item.inf1.padding);

            for (const auto& e : item.inf1.entries) {
                writer.Write(e.stringOffset);
                if (item.inf1.entrySize == 20) {
                    writer.Write(e.messageId);
                    writer.Write(e.eventLabelId);
                    writer.Write(e.seSpeaker);
                    writer.Write(e.fukiKind);
                    writer.Write(e.outputType);
                    writer.Write(e.fukiPosType);
                    writer.Write(e.subMsgIndex);
                    writer.Write(e.arrange);
                    writer.Write(e.seMood);
                    writer.Write(e.cameraId);
                    writer.Write(e.baseAnmId);
                    writer.Write(e.faceAnmId);
                    writer.Write(e.boxLineCount);
                } else if (item.inf1.entrySize == 8) {
                    writer.Write(e.unitSingular);
                    writer.Write(e.unitPlural);
                } else if (!e.extra.empty()) {
                    WriteBytes(writer, e.extra.data(), e.extra.size());
                }
            }

            if (!item.inf1.extraPadding.empty()) {
                WriteBytes(writer, item.inf1.extraPadding.data(), item.inf1.extraPadding.size());
            }
            break;
        }

        case gcesfa::formats::BmgBlockKind::Dat1: {
            WriteFourCC(writer, item.dat1.tag);
            writer.Write(item.dat1.size);
            if (!item.dat1.data.empty()) {
                WriteBytes(writer, item.dat1.data.data(), item.dat1.data.size());
            }
            break;
        }

        case gcesfa::formats::BmgBlockKind::Str1: {
            WriteFourCC(writer, item.str1.tag);
            writer.Write(item.str1.size);
            if (!item.str1.data.empty()) {
                WriteBytes(writer, item.str1.data.data(), item.str1.data.size());
            }
            break;
        }

        case gcesfa::formats::BmgBlockKind::Mid1: {
            WriteFourCC(writer, item.mid1.tag);
            writer.Write(item.mid1.size);
            writer.Write(item.mid1.entryNum);
            writer.Write(item.mid1.format);
            writer.Write(item.mid1.padding);
            writer.Write(item.mid1.reserved);

            for (uint32_t id : item.mid1.messageIDs) {
                writer.Write(id);
            }

            if (!item.mid1.extraPadding.empty()) {
                WriteBytes(writer, item.mid1.extraPadding.data(), item.mid1.extraPadding.size());
            }
            break;
        }

        case gcesfa::formats::BmgBlockKind::Flw1: {
            WriteFourCC(writer, item.flw1.tag);
            writer.Write(item.flw1.size);
            writer.Write(item.flw1.nodeNum);
            writer.Write(item.flw1.branchNum);
            writer.Write(item.flw1.padding);

            for (const auto& n : item.flw1.nodes) {
                writer.Write(n.type);
                writer.Write(n.field01);
                writer.Write(n.msgIndex);

                if (n.type == static_cast<uint8_t>(gcesfa::formats::BmgFlowNodeType::Event)) {
                    const uint32_t unionValue = (static_cast<uint32_t>(n.nextNodeIndex) << 16) | n.param;
                    writer.Write(unionValue);
                } else {
                    writer.Write(n.nextNodeIndex);
                    writer.Write(n.param);
                }
            }

            for (uint16_t b : item.flw1.branches) {
                writer.Write(b);
            }

            if (!item.flw1.extraPadding.empty()) {
                WriteBytes(writer, item.flw1.extraPadding.data(), item.flw1.extraPadding.size());
            }
            break;
        }

        case gcesfa::formats::BmgBlockKind::Fli1: {
            WriteFourCC(writer, item.fli1.tag);
            writer.Write(item.fli1.size);
            writer.Write(item.fli1.entryNum);
            writer.Write(item.fli1.entrySize);
            writer.Write(item.fli1.padding);
            writer.Write(item.fli1.reserved);

            for (const auto& e : item.fli1.entries) {
                writer.Write(e.labelId);
                writer.Write(e.nodeIndex);
                writer.Write(e.padding);
            }

            if (!item.fli1.data.empty()) {
                WriteBytes(writer, item.fli1.data.data(), item.fli1.data.size());
            }
            break;
        }

        case gcesfa::formats::BmgBlockKind::Generic: {
            WriteFourCC(writer, item.generic.tag);
            writer.Write(item.generic.size);
            if (!item.generic.data.empty()) {
                WriteBytes(writer, item.generic.data.data(), item.generic.data.size());
            }
            break;
        }
        }
    }

    uint32_t currentWritten = 32;
    for (const auto& item : bmg->blocks) {
        switch (item.kind) {
        case gcesfa::formats::BmgBlockKind::Inf1: currentWritten += item.inf1.size; break;
        case gcesfa::formats::BmgBlockKind::Dat1: currentWritten += item.dat1.size; break;
        case gcesfa::formats::BmgBlockKind::Str1: currentWritten += item.str1.size; break;
        case gcesfa::formats::BmgBlockKind::Mid1: currentWritten += item.mid1.size; break;
        case gcesfa::formats::BmgBlockKind::Flw1: currentWritten += item.flw1.size; break;
        case gcesfa::formats::BmgBlockKind::Fli1: currentWritten += item.fli1.size; break;
        case gcesfa::formats::BmgBlockKind::Generic: currentWritten += item.generic.size; break;
        }
    }
    while (currentWritten < totalFileSize) {
        writer.Write(static_cast<uint8_t>(0));
        currentWritten++;
    }
}

} // anonymous namespace

void gcesfa::formats::RegisterBmg(esfa::interface::Registry& registry)
{
    registry.RegisterReader("bmg", ParseBmg);
    registry.RegisterWriter("bmg", ExportBmg);
    registry.RegisterReader("bmg1", ParseBmg);
    registry.RegisterWriter("bmg1", ExportBmg);
}
