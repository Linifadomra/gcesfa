#include "gcesfa/formats/j3d/j3d.hpp"
#include "gcesfa/logger.hpp"
#include "gcesfa/utils/writer_utils.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
#include <cinttypes>

namespace {

constexpr size_t kBlockHeaderSize = 0x08;

constexpr uint32_t kTagInf1 = 'INF1';
constexpr uint32_t kTagVtx1 = 'VTX1';
constexpr uint32_t kTagEvp1 = 'EVP1';
constexpr uint32_t kTagDrw1 = 'DRW1';
constexpr uint32_t kTagJnt1 = 'JNT1';
constexpr uint32_t kTagShp1 = 'SHP1';
constexpr uint32_t kTagMat2 = 'MAT2';
constexpr uint32_t kTagMat3 = 'MAT3';
constexpr uint32_t kTagMat4 = 'MAT4';
constexpr uint32_t kTagTex1 = 'TEX1';
constexpr uint32_t kTagMdl3 = 'MDL3';

constexpr uint32_t kGxVaNull = 0xFFu;
constexpr uint32_t kGxVaPos = 9u;
constexpr uint32_t kGxVaNrm = 10u;
constexpr uint32_t kGxVaClr0 = 11u;
constexpr uint32_t kGxVaClr1 = 12u;
constexpr uint32_t kGxVaTex0 = 13u;
constexpr uint32_t kGxVaTex7 = 20u;

constexpr uint32_t kGxU16 = 2u;
constexpr uint32_t kGxS16 = 3u;
constexpr uint32_t kGxF32 = 4u;
constexpr uint32_t kGxRgb565 = 0u;
constexpr uint32_t kGxRgba4 = 3u;

std::string Hex(size_t value)
{
    static const char* digits = "0123456789ABCDEF";
    std::string out = "0x";
    bool leading = true;
    for (int shift = 28; shift >= 0; shift -= 4)
    {
        const size_t nibble = (value >> shift) & 0xF;
        if (nibble != 0 || !leading || shift == 0)
        {
            out.push_back(digits[nibble]);
            leading = false;
        }
    }
    return out;
}

size_t VertexArrayComponentSize(uint32_t type, bool valid)
{
    if (!valid) return 2; // GX_S16
    if (type == kGxU16 || type == kGxS16) return 2;
    if (type == kGxF32) return 4;
    return 1; // GX_U8 / GX_S8
}

size_t VertexColorComponentSize(uint32_t type, bool valid)
{
    if (!valid) return 1; // GX_RGBA8
    if (type == kGxRgb565 || type == kGxRgba4) return 2;
    return 1;
}

class J3DBlockSwapper
{
public:
    J3DBlockSwapper(uint8_t* payload, size_t payloadSize)
        : mData(payload), mSize(payloadSize)
    {
    }

    void Run(uint32_t tag)
    {
        switch (tag)
        {
        case kTagInf1: SwapInformation(); break;
        case kTagVtx1: SwapVertex(); break;
        case kTagEvp1: SwapEnvelope(); break;
        case kTagDrw1: SwapDraw(); break;
        case kTagJnt1: SwapJoint(); break;
        case kTagShp1: SwapShape(); break;
        case kTagMat2: SwapMaterialV21(); break;
        case kTagMat3: SwapMaterial(false); break;
        case kTagMat4: SwapMaterial(true); break;
        case kTagTex1: SwapTexture(); break;
        case kTagMdl3: SwapMaterialDL(); break;
        default:
            gcesfa::log(gcesfa::LogLevel::Debug, "[GCESFA] Unknown J3D Tag 0x%X\n", tag);
            break;
        }
    }

private:
    size_t BlockEnd() const { return kBlockHeaderSize + mSize; }

    size_t Index(size_t offset, size_t length, const char* what) const
    {
        if (offset < kBlockHeaderSize)
        {
            throw std::runtime_error(
                std::string("J3D ") + what + " at offset " + Hex(offset) +
                " overlaps the block header");
        }
        const size_t index = offset - kBlockHeaderSize;
        if (index > mSize || length > mSize - index)
        {
            throw std::runtime_error(
                std::string("J3D ") + what + " at offset " + Hex(offset) + " needs " +
                std::to_string(length) + " bytes but the block holds only " +
                std::to_string(mSize) + " bytes of payload");
        }
        return index;
    }

    uint32_t PeekU32(size_t offset, const char* what) const
    {
        const size_t i = Index(offset, 4, what);
        return (static_cast<uint32_t>(mData[i + 0]) << 24) |
               (static_cast<uint32_t>(mData[i + 1]) << 16) |
               (static_cast<uint32_t>(mData[i + 2]) << 8) |
                static_cast<uint32_t>(mData[i + 3]);
    }

    uint16_t PeekU16(size_t offset, const char* what) const
    {
        const size_t i = Index(offset, 2, what);
        return static_cast<uint16_t>((static_cast<uint32_t>(mData[i]) << 8) | mData[i + 1]);
    }

    void SwapU32(size_t offset, const char* what)
    {
        const size_t i = Index(offset, 4, what);
        std::swap(mData[i + 0], mData[i + 3]);
        std::swap(mData[i + 1], mData[i + 2]);
    }

    void SwapU16(size_t offset, const char* what)
    {
        const size_t i = Index(offset, 2, what);
        std::swap(mData[i + 0], mData[i + 1]);
    }

    void SwapU32Count(size_t offset, size_t count, const char* what)
    {
        for (size_t i = 0; i < count; ++i) SwapU32(offset + i * 4, what);
    }

    void SwapU16Count(size_t offset, size_t count, const char* what)
    {
        for (size_t i = 0; i < count; ++i) SwapU16(offset + i * 2, what);
    }

    void SwapSpan(size_t begin, size_t end, size_t unit, const char* what)
    {
        if (begin == 0 || end <= begin) return;
        const size_t count = (end - begin) / unit;
        if (unit == 4) SwapU32Count(begin, count, what);
        else if (unit == 2) SwapU16Count(begin, count, what);
    }

    void SwapNameTable(size_t offset, const char* what)
    {
        if (offset == 0) return;
        const uint16_t entries = PeekU16(offset, what);
        SwapU16(offset, what);
        SwapU16Count(offset + 4, static_cast<size_t>(entries) * 2, what);
    }

    std::vector<uint32_t> ReadOffsets(size_t first, size_t count, const char* what)
    {
        std::vector<uint32_t> offsets;
        offsets.reserve(count);
        for (size_t i = 0; i < count; ++i)
        {
            offsets.push_back(PeekU32(first + i * 4, what));
        }
        for (size_t i = 0; i < count; ++i)
        {
            SwapU32(first + i * 4, what);
        }
        return offsets;
    }

    size_t NextOffset(const std::vector<uint32_t>& offsets, uint32_t offset) const
    {
        size_t end = BlockEnd();
        for (uint32_t candidate : offsets)
        {
            if (candidate > offset && candidate < end) end = candidate;
        }
        return end;
    }

    void SwapInformation()
    {
        SwapU16(0x08, "INF1 flags");
        SwapU16(0x0A, "INF1 padding");
        SwapU32(0x0C, "INF1 packet count");
        SwapU32(0x10, "INF1 vertex count");
        const uint32_t hierarchy = PeekU32(0x14, "INF1 hierarchy offset");
        SwapU32(0x14, "INF1 hierarchy offset");
        if (hierarchy == 0) return;

        for (size_t entry = hierarchy; entry + 4 <= BlockEnd(); entry += 4)
        {
            const uint16_t type = PeekU16(entry, "INF1 hierarchy type");
            SwapU16(entry, "INF1 hierarchy type");
            SwapU16(entry + 2, "INF1 hierarchy value");
            if (type == 0) break;
        }
    }

    void SwapArrayUnit(size_t startFileOffset, size_t endFileOffset, size_t unitSize)
    {
        if (unitSize <= 1 || endFileOffset <= startFileOffset) return;

        const size_t start = Index(startFileOffset, 1, "VTX1 array");
        const size_t length = endFileOffset - startFileOffset;
        const size_t count = length / unitSize;

        for (size_t i = 0; i < count; ++i)
        {
            const size_t base = start + i * unitSize;
            for (size_t b = 0; b < unitSize / 2; ++b)
            {
                std::swap(mData[base + b], mData[base + unitSize - 1 - b]);
            }
        }
    }

    void SwapVertex()
    {
        const std::vector<uint32_t> offsets = ReadOffsets(0x08, 14, "VTX1 array offset");

        struct AttrFmt
        {
            uint32_t type = 0;
            bool valid = false;
        };

        AttrFmt posFmt;
        AttrFmt nrmFmt;
        AttrFmt clr0Fmt;
        AttrFmt clr1Fmt;
        AttrFmt texFmt[8];

        if (offsets[0] != 0)
        {
            for (size_t entry = offsets[0]; entry + 16 <= BlockEnd(); entry += 16)
            {
                const uint32_t attr = PeekU32(entry, "VTX1 attribute");
                const uint32_t type = PeekU32(entry + 8, "VTX1 component type");
                SwapU32(entry + 0, "VTX1 attribute");
                SwapU32(entry + 4, "VTX1 component count");
                SwapU32(entry + 8, "VTX1 component type");

                if (attr == kGxVaPos) posFmt = {type, true};
                else if (attr == kGxVaNrm) nrmFmt = {type, true};
                else if (attr == kGxVaClr0) clr0Fmt = {type, true};
                else if (attr == kGxVaClr1) clr1Fmt = {type, true};
                else if (attr >= kGxVaTex0 && attr <= kGxVaTex7) texFmt[attr - kGxVaTex0] = {type, true};

                if (attr == kGxVaNull) break;
            }
        }

        std::vector<uint32_t> boundaries;
        boundaries.reserve(offsets.size());
        for (uint32_t off : offsets)
        {
            if (off != 0) boundaries.push_back(off);
        }
        std::sort(boundaries.begin(), boundaries.end());

        auto arrayEnd = [&](uint32_t start) -> size_t {
            for (uint32_t off : boundaries)
            {
                if (off > start) return off;
            }
            return BlockEnd();
        };

        auto swapArray = [&](uint32_t start, size_t unitSize) {
            if (start != 0) SwapArrayUnit(start, arrayEnd(start), unitSize);
        };

        swapArray(offsets[1], VertexArrayComponentSize(posFmt.type, posFmt.valid));
        swapArray(offsets[2], VertexArrayComponentSize(nrmFmt.type, nrmFmt.valid));
        swapArray(offsets[3], VertexArrayComponentSize(nrmFmt.type, nrmFmt.valid));
        swapArray(offsets[4], VertexColorComponentSize(clr0Fmt.type, clr0Fmt.valid));
        swapArray(offsets[5], VertexColorComponentSize(clr1Fmt.type, clr1Fmt.valid));

        for (size_t i = 0; i < 8; ++i)
        {
            swapArray(offsets[6 + i], VertexArrayComponentSize(texFmt[i].type, texFmt[i].valid));
        }
    }

    void SwapEnvelope()
    {
        SwapU16(0x08, "EVP1 matrix count");
        SwapU16(0x0A, "EVP1 padding");
        const std::vector<uint32_t> offsets = ReadOffsets(0x0C, 4, "EVP1 array offset");

        SwapSpan(offsets[1], NextOffset(offsets, offsets[1]), 2, "EVP1 mix index");
        SwapSpan(offsets[2], NextOffset(offsets, offsets[2]), 4, "EVP1 mix weight");
        SwapSpan(offsets[3], NextOffset(offsets, offsets[3]), 4, "EVP1 inverse joint matrix");
    }

    void SwapDraw()
    {
        SwapU16(0x08, "DRW1 matrix count");
        SwapU16(0x0A, "DRW1 padding");
        const std::vector<uint32_t> offsets = ReadOffsets(0x0C, 2, "DRW1 array offset");

        SwapSpan(offsets[1], NextOffset(offsets, offsets[1]), 2, "DRW1 matrix index");
    }

    void SwapJoint()
    {
        SwapU16(0x08, "JNT1 joint count");
        SwapU16(0x0A, "JNT1 padding");
        const std::vector<uint32_t> offsets = ReadOffsets(0x0C, 3, "JNT1 array offset");

        if (offsets[0] != 0)
        {
            const size_t end = NextOffset(offsets, offsets[0]);
            for (size_t entry = offsets[0]; entry + 0x40 <= end; entry += 0x40)
            {
                SwapU16(entry + 0x00, "JNT1 kind");
                SwapU32Count(entry + 0x04, 3, "JNT1 scale");
                SwapU16Count(entry + 0x10, 4, "JNT1 rotation");
                SwapU32Count(entry + 0x18, 3, "JNT1 translation");
                SwapU32(entry + 0x24, "JNT1 radius");
                SwapU32Count(entry + 0x28, 3, "JNT1 bounding minimum");
                SwapU32Count(entry + 0x34, 3, "JNT1 bounding maximum");
            }
        }

        SwapSpan(offsets[1], NextOffset(offsets, offsets[1]), 2, "JNT1 index table");
        SwapNameTable(offsets[2], "JNT1 name table");
    }

    void SwapShape()
    {
        SwapU16(0x08, "SHP1 shape count");
        SwapU16(0x0A, "SHP1 padding");
        const std::vector<uint32_t> offsets = ReadOffsets(0x0C, 8, "SHP1 array offset");

        if (offsets[0] != 0)
        {
            const size_t end = NextOffset(offsets, offsets[0]);
            for (size_t entry = offsets[0]; entry + 0x28 <= end; entry += 0x28)
            {
                SwapU16Count(entry + 0x02, 4, "SHP1 shape index");
                SwapU32(entry + 0x0C, "SHP1 radius");
                SwapU32Count(entry + 0x10, 3, "SHP1 bounding minimum");
                SwapU32Count(entry + 0x1C, 3, "SHP1 bounding maximum");
            }
        }

        SwapSpan(offsets[1], NextOffset(offsets, offsets[1]), 2, "SHP1 index table");
        SwapNameTable(offsets[2], "SHP1 name table");

        if (offsets[3] != 0)
        {
            const size_t end = NextOffset(offsets, offsets[3]);
            for (size_t entry = offsets[3]; entry + 8 <= end; entry += 8)
            {
                SwapU32(entry + 0, "SHP1 vertex descriptor attribute");
                SwapU32(entry + 4, "SHP1 vertex descriptor type");
            }
        }

        SwapSpan(offsets[4], NextOffset(offsets, offsets[4]), 2, "SHP1 matrix table");

        if (offsets[6] != 0)
        {
            const size_t end = NextOffset(offsets, offsets[6]);
            for (size_t entry = offsets[6]; entry + 8 <= end; entry += 8)
            {
                SwapU16(entry + 0x00, "SHP1 matrix use index");
                SwapU16(entry + 0x02, "SHP1 matrix use count");
                SwapU32(entry + 0x04, "SHP1 first matrix index");
            }
        }

        if (offsets[7] != 0)
        {
            const size_t end = NextOffset(offsets, offsets[7]);
            for (size_t entry = offsets[7]; entry + 8 <= end; entry += 8)
            {
                SwapU32(entry + 0x00, "SHP1 display list size");
                SwapU32(entry + 0x04, "SHP1 display list index");
            }
        }
    }

    void SwapTexMtxInfo(size_t entry)
    {
        SwapU32Count(entry + 0x04, 3, "MAT3 texture matrix centre");
        SwapU32Count(entry + 0x10, 2, "MAT3 texture matrix scale");
        SwapU16Count(entry + 0x18, 2, "MAT3 texture matrix rotation");
        SwapU32Count(entry + 0x1C, 2, "MAT3 texture matrix translation");
        SwapU32Count(entry + 0x24, 16, "MAT3 texture effect matrix");
    }

    void SwapMaterial(bool isMat4)
    {
        SwapU16(0x08, "MAT3 material count");
        SwapU16(0x0A, "MAT3 padding");
        const std::vector<uint32_t> offsets = ReadOffsets(0x0C, isMat4 ? 31 : 30, "MAT3 array offset");

        if (offsets[0] != 0)
        {
            const size_t end = NextOffset(offsets, offsets[0]);
            const size_t stride = isMat4 ? 0x14E : 0x14C;
            for (size_t entry = offsets[0]; entry + stride <= end; entry += stride)
            {
                SwapSpan(entry + 0x008, entry + 0x09C, 2, "MAT3 material index");
                SwapSpan(entry + 0x0BC, entry + stride, 2, "MAT3 material index");
            }
        }

        SwapSpan(offsets[1], NextOffset(offsets, offsets[1]), 2, "MAT3 material id");
        SwapNameTable(offsets[2], "MAT3 name table");

        if (offsets[3] != 0)
        {
            const size_t end = NextOffset(offsets, offsets[3]);
            for (size_t entry = offsets[3]; entry + 0x138 <= end; entry += 0x138)
            {
                for (size_t mtx = 0; mtx < 3; ++mtx)
                {
                    SwapU32Count(entry + 0x014 + mtx * 0x1C, 6, "MAT3 indirect matrix");
                }
            }
        }

        SwapSpan(offsets[4], NextOffset(offsets, offsets[4]), 4, "MAT3 cull mode");

        if (offsets[9] != 0)
        {
            const size_t end = NextOffset(offsets, offsets[9]);
            for (size_t entry = offsets[9]; entry + 0x34 <= end; entry += 0x34)
            {
                SwapU32Count(entry + 0x00, 3, "MAT3 light position");
                SwapU32Count(entry + 0x0C, 3, "MAT3 light direction");
                SwapU32Count(entry + 0x1C, 3, "MAT3 light cosine attenuation");
                SwapU32Count(entry + 0x28, 3, "MAT3 light distance attenuation");
            }
        }

        for (size_t slot = 13; slot <= 14; ++slot)
        {
            if (offsets[slot] == 0) continue;
            const size_t end = NextOffset(offsets, offsets[slot]);
            for (size_t entry = offsets[slot]; entry + 0x64 <= end; entry += 0x64)
            {
                SwapTexMtxInfo(entry);
            }
        }

        SwapSpan(offsets[15], NextOffset(offsets, offsets[15]), 2, "MAT3 texture number");
        SwapSpan(offsets[17], NextOffset(offsets, offsets[17]), 2, "MAT3 tev colour");

        if (offsets[23] != 0)
        {
            const size_t end = NextOffset(offsets, offsets[23]);
            for (size_t entry = offsets[23]; entry + 0x2C <= end; entry += 0x2C)
            {
                SwapU16(entry + 0x02, "MAT3 fog centre"); // 23 + 2 = 25
                SwapU32Count(entry + 0x04, 4, "MAT3 fog range"); // 25 + 4
                SwapU16Count(entry + 0x18, 10, "MAT3 fog adjustment table");
            }
        }

        if (offsets[29] != 0)
        {
            const size_t end = NextOffset(offsets, offsets[29]);
            for (size_t entry = offsets[29]; entry + 0x10 <= end; entry += 0x10)
            {
                SwapU32Count(entry + 0x04, 3, "MAT3 NBT scale");
            }
        }

        if(isMat4 && offsets[30] != 0) {
            const size_t end = NextOffset(offsets, offsets[30]);
            for (size_t entry = offsets[30]; entry + sizeof(float) * 5 <= end; entry += sizeof(float) * 5)
            {
                SwapU32Count(entry, 5, "MAT4 polygon offset");
            }
        }
    }

    void SwapTexMtxInfoV21(size_t entry)
    {
        SwapU32Count(entry + 0x04, 3, "MAT2 texture matrix centre");
        SwapU32Count(entry + 0x10, 2, "MAT2 texture matrix scale");
        SwapU16Count(entry + 0x18, 2, "MAT2 texture matrix rotation");
        SwapU32Count(entry + 0x1C, 2, "MAT2 texture matrix translation");
        SwapU32Count(entry + 0x24, 16, "MAT2 texture effect matrix");
    }

    // based on J3DMaterialInitData_v21, other versions of BMD may need to adjust the parser
    void SwapMaterialV21()
    {
        SwapU16(0x08, "MAT2 material count");
        SwapU16(0x0A, "MAT2 padding");

        const std::vector<uint32_t> offsets =
            ReadOffsets(0x0C, 27, "MAT2 array offset");

        if (offsets[0] != 0)
        {
            const size_t end = NextOffset(offsets, offsets[0]);

            for (size_t entry = offsets[0]; entry + 0x138 <= end; entry += 0x138)
            {
                SwapSpan(entry + 0x008, entry + 0x088, 2, "MAT2 material index");
                SwapSpan(entry + 0x0A8, entry + 0x138, 2, "MAT2 material index");
            }
        }

        SwapSpan(
            offsets[1],
            NextOffset(offsets, offsets[1]),
            2,
            "MAT2 material id"
        );

        SwapNameTable(offsets[2], "MAT2 name table");

        SwapSpan(
            offsets[3],
            NextOffset(offsets, offsets[3]),
            4,
            "MAT2 cull mode"
        );

        for (size_t slot : {10u, 11u})
        {
            if (offsets[slot] == 0) continue;

            const size_t end = NextOffset(offsets, offsets[slot]);

            for (size_t entry = offsets[slot]; entry + 0x64 <= end; entry += 0x64)
            {
                SwapTexMtxInfoV21(entry);
            }
        }

        SwapSpan(
            offsets[12],
            NextOffset(offsets, offsets[12]),
            2,
            "MAT2 texture number"
        );

        SwapSpan(
            offsets[14],
            NextOffset(offsets, offsets[14]),
            2,
            "MAT2 tev colour"
        );

        if (offsets[20] != 0)
        {
            const size_t end = NextOffset(offsets, offsets[20]);

            for (size_t entry = offsets[20]; entry + 0x2C <= end; entry += 0x2C)
            {
                SwapU16(entry + 0x02, "MAT2 fog centre");
                SwapU32Count(entry + 0x04, 4, "MAT2 fog range");
                SwapU16Count(entry + 0x18, 10, "MAT2 fog adjustment table");
            }
        }

        if (offsets[26] != 0)
        {
            const size_t end = NextOffset(offsets, offsets[26]);

            for (size_t entry = offsets[26]; entry + 0x10 <= end; entry += 0x10)
            {
                SwapU32Count(entry + 0x04, 3, "MAT2 NBT scale");
            }
        }
    }

    void SwapTexture()
    {
        const uint16_t textureNum = PeekU16(0x08, "TEX1 texture count");
        SwapU16(0x08, "TEX1 texture count");
        SwapU16(0x0A, "TEX1 padding");
        const std::vector<uint32_t> offsets = ReadOffsets(0x0C, 2, "TEX1 array offset");

        if (offsets[0] != 0)
        {
            for (size_t i = 0; i < textureNum; ++i)
            {
                const size_t entry = offsets[0] + i * 0x20;
                if (entry + 0x20 > BlockEnd()) break;

                SwapU16(entry + 0x02, "TEX1 width");
                SwapU16(entry + 0x04, "TEX1 height");
                SwapU16(entry + 0x0A, "TEX1 palette entry count");
                SwapU32(entry + 0x0C, "TEX1 palette offset");
                SwapU16(entry + 0x1A, "TEX1 level of detail bias");
                SwapU32(entry + 0x1C, "TEX1 image data offset");
            }
        }

        SwapNameTable(offsets[1], "TEX1 name table");
    }

    void SwapMaterialDL()
    {
        const uint16_t materialNum = PeekU16(0x08, "MDL3 material count");
        SwapU16(0x08, "MDL3 material count");
        SwapU16(0x0A, "MDL3 padding");
        const std::vector<uint32_t> offsets = ReadOffsets(0x0C, 6, "MDL3 array offset");

        if (offsets[0] != 0)
        {
            for (size_t i = 0; i < materialNum; ++i)
            {
                const size_t entry = offsets[0] + i * 8;
                if (entry + 8 > BlockEnd()) break;
                SwapU32(entry + 0x00, "MDL3 display list offset");
                SwapU32(entry + 0x04, "MDL3 display list size");
            }
        }

        if (offsets[1] != 0)
        {
            for (size_t i = 0; i < materialNum; ++i)
            {
                const size_t entry = offsets[1] + i * 0x10;
                if (entry + 0x10 > BlockEnd()) break;
                SwapU16Count(entry, 6, "MDL3 patching info");
            }
        }

        if (offsets[2] != 0)
        {
            for (size_t i = 0; i < materialNum; ++i)
            {
                const size_t entry = offsets[2] + i * 8;
                if (entry + 8 > BlockEnd()) break;
                SwapU32(entry + 0x00, "MDL3 current matrix index register A");
                SwapU32(entry + 0x04, "MDL3 current matrix index register B");
            }
        }

        SwapNameTable(offsets[5], "MDL3 name table");
    }

    uint8_t* mData;
    size_t mSize;
};

} // namespace

namespace gcesfa::formats {

bool ParseJ3DAnimContainer(const uint8_t* data, size_t size, J3DAnimContainer& out)
{
    out = J3DAnimContainer{};
    if (data == nullptr || size < 0x20) return false;
    if (std::memcmp(data, "J3D1", 4) != 0 && std::memcmp(data, "J3D2", 4) != 0) return false;

    out.magic1 = gcesfa::utils::ReadBE32(data + 0x00);
    out.magic2 = gcesfa::utils::ReadBE32(data + 0x04);
    const uint32_t blockNum = gcesfa::utils::ReadBE32(data + 0x0C);
    if (blockNum == 0 || blockNum > 64) return false;
    std::memcpy(out.svnRevision.data(), data + 0x10, 16);

    size_t cursor = 0x20;
    for (uint32_t blockIndex = 0; blockIndex < blockNum && cursor + 8 <= size; ++blockIndex) {
        const uint32_t tag = gcesfa::utils::ReadBE32(data + cursor);
        const uint32_t blockSize = gcesfa::utils::ReadBE32(data + cursor + 4);
        if (blockSize < 8) return false;

        const uint8_t* payload = data + cursor + 8;
        const size_t available = size - (cursor + 8);
        const size_t payloadSize = std::min<size_t>(blockSize - 8, available);

        J3DAnimBlock block;
        block.tag = tag;
        block.declaredSize = blockSize;
        if (payloadSize >= 4) {
            block.hasHeader = true;
            block.loopMode = payload[0];
            block.duration = gcesfa::utils::ReadBE16(payload + 2);
        }
        block.payload.assign(payload, payload + payloadSize);
        out.blocks.push_back(std::move(block));
        cursor += blockSize;
    }

    return !out.blocks.empty();
}

bool SerializeJ3DAnimContainer(const J3DAnimContainer& container, std::vector<uint8_t>& out)
{
    out.clear();
    if (container.blocks.empty()) return false;

    auto pushBE32 = [](std::vector<uint8_t>& dst, uint32_t value) {
        dst.push_back(static_cast<uint8_t>((value >> 24) & 0xFFu));
        dst.push_back(static_cast<uint8_t>((value >> 16) & 0xFFu));
        dst.push_back(static_cast<uint8_t>((value >> 8) & 0xFFu));
        dst.push_back(static_cast<uint8_t>(value & 0xFFu));
    };

    std::vector<uint8_t> body;
    for (const J3DAnimBlock& block : container.blocks) {
        std::vector<uint8_t> payload = block.payload;
        if (block.hasHeader && payload.size() >= 4) {
            payload[0] = block.loopMode;
            payload[2] = static_cast<uint8_t>((block.duration >> 8) & 0xFFu);
            payload[3] = static_cast<uint8_t>(block.duration & 0xFFu);
        }
        const uint32_t blockSize = (block.declaredSize >= 8u)
            ? block.declaredSize
            : static_cast<uint32_t>(8u + payload.size());
        pushBE32(body, block.tag);
        pushBE32(body, blockSize);
        body.insert(body.end(), payload.begin(), payload.end());
    }

    const uint32_t totalSize = static_cast<uint32_t>(0x20u + body.size());
    out.reserve(totalSize);
    pushBE32(out, container.magic1);
    pushBE32(out, container.magic2);
    pushBE32(out, totalSize);
    pushBE32(out, static_cast<uint32_t>(container.blocks.size()));
    out.insert(out.end(), container.svnRevision.begin(), container.svnRevision.end());
    out.insert(out.end(), body.begin(), body.end());
    return true;
}

void SwapJ3DBlockInPlace(uint32_t tag, uint8_t* payload, size_t payloadSize)
{
    if (payload == nullptr || payloadSize == 0) return;
    J3DBlockSwapper(payload, payloadSize).Run(tag);
}

void SwapJ3DFileInPlace(uint8_t* data, size_t size)
{
    if (data == nullptr || size < 0x20) return;
    if (std::memcmp(data, "J3D2", 4) != 0) return;

    auto swapU32 = [](uint8_t* ptr) {
        std::swap(ptr[0], ptr[3]);
        std::swap(ptr[1], ptr[2]);
    };

    const uint32_t blockNum = gcesfa::utils::ReadBE32(data + 0x0C);
    swapU32(data + 0x00);
    swapU32(data + 0x04);
    swapU32(data + 0x08);
    swapU32(data + 0x0C);

    size_t cursor = 0x20;
    for (uint32_t blockIndex = 0; blockIndex < blockNum && cursor + 8 <= size; ++blockIndex) {
        const uint32_t tag = gcesfa::utils::ReadBE32(data + cursor);
        const uint32_t blockSize = gcesfa::utils::ReadBE32(data + cursor + 4);
        if (blockSize < 8 || cursor + blockSize > size) break;
        swapU32(data + cursor);
        swapU32(data + cursor + 4);
        SwapJ3DBlockInPlace(tag, data + cursor + 8, blockSize - 8);
        cursor += blockSize;
    }
}

} // namespace gcesfa::formats
