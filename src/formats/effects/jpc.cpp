/**
 * @file jpc.cpp
 *
 * Parser and exporter for Nintendo JSystem JPC particle container and JPA particle formats.
 *
 * References:
 *  - https://github.com/LagoLunatic/GCFT
 *  - JSystem JParticle (JPAResourceLoader.cpp, JPADynamicsBlock.h, JPAFieldBlock.h, JPAKeyBlock.h)
 */

#include "gcesfa/formats/effects/jpc.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/stream.hpp"
#include "gcesfa/utils/error_utils.hpp"
#include "gcesfa/utils/writer_utils.hpp"

namespace {

using gcesfa::utils::Align32;
using gcesfa::utils::WriteBytes;
using gcesfa::utils::WriteFourCC;

using gcesfa::formats::JpaBaseShapeBlock;
using gcesfa::formats::JpaBlock;
using gcesfa::formats::JpaBlockKind;
using gcesfa::formats::JpaChildShapeBlock;
using gcesfa::formats::JpaColorAnmKey;
using gcesfa::formats::JpaDynamicsBlock;
using gcesfa::formats::JpaExtraShapeBlock;
using gcesfa::formats::JpaExTexShapeBlock;
using gcesfa::formats::JpaFieldBlock;
using gcesfa::formats::JpaKeyBlock;
using gcesfa::formats::JpaTextureIndexBlock;

constexpr size_t kJpaBlockHeaderSize = 0x08;
constexpr size_t kResTimgSize = 0x20;

// Block tag constants.
constexpr uint32_t kTagBem1 = 0x42454D31u;
constexpr uint32_t kTagBsp1 = 0x42535031u;
constexpr uint32_t kTagEsp1 = 0x45535031u;
constexpr uint32_t kTagSsp1 = 0x53535031u;
constexpr uint32_t kTagEtx1 = 0x45545831u;
constexpr uint32_t kTagFld1 = 0x464C4431u;
constexpr uint32_t kTagKfa1 = 0x4B464131u;
constexpr uint32_t kTagTdb1 = 0x54444231u;

// BSP1 flag bit that enables the texture-coordinate SRT animation table.
constexpr uint32_t kBsp1TexCrdAnmFlag = 0x01000000u;

JpaBlockKind KindForTag(uint32_t tag)
{
    switch (tag) {
    case kTagBem1: return JpaBlockKind::Bem1;
    case kTagBsp1: return JpaBlockKind::Bsp1;
    case kTagEsp1: return JpaBlockKind::Esp1;
    case kTagSsp1: return JpaBlockKind::Ssp1;
    case kTagEtx1: return JpaBlockKind::Etx1;
    case kTagFld1: return JpaBlockKind::Fld1;
    case kTagKfa1: return JpaBlockKind::Kfa1;
    case kTagTdb1: return JpaBlockKind::Tdb1;
    default: return JpaBlockKind::Generic;
    }
}


struct BeCursor
{
    explicit BeCursor(const uint8_t* data, size_t size) : p(data), n(size) {}

    bool Has(size_t len) const { return o + len <= n; }

    uint8_t U8()
    {
        if (!Has(1)) { o += 1; return 0; }
        return p[o++];
    }

    uint16_t U16()
    {
        if (!Has(2)) { o += 2; return 0; }
        const uint16_t v = static_cast<uint16_t>((static_cast<uint16_t>(p[o]) << 8) | p[o + 1]);
        o += 2;
        return v;
    }

    int16_t S16() { return static_cast<int16_t>(U16()); }

    uint32_t U32()
    {
        if (!Has(4)) { o += 4; return 0; }
        const uint32_t v = (static_cast<uint32_t>(p[o + 0]) << 24) |
                           (static_cast<uint32_t>(p[o + 1]) << 16) |
                           (static_cast<uint32_t>(p[o + 2]) << 8) |
                            static_cast<uint32_t>(p[o + 3]);
        o += 4;
        return v;
    }

    float F32()
    {
        const uint32_t u = U32();
        float f = 0.0f;
        std::memcpy(&f, &u, sizeof(f));
        return f;
    }

    const uint8_t* p;
    size_t n;
    size_t o = 0;
};

void ReadColorAnmTable(const uint8_t* p, size_t n, int16_t offset, uint8_t keyNum,
                       std::vector<JpaColorAnmKey>& dst)
{
    if (offset <= 0 || keyNum == 0) {
        return;
    }
    const size_t base = static_cast<size_t>(offset) - kJpaBlockHeaderSize;
    if (base >= n) {
        return;
    }
    dst.resize(keyNum);
    for (size_t i = 0; i < keyNum; ++i) {
        const size_t e = base + i * 6;
        if (e + 2 <= n) {
            dst[i].index = static_cast<int16_t>((static_cast<uint16_t>(p[e]) << 8) | p[e + 1]);
        }
        for (size_t c = 0; c < 4; ++c) {
            dst[i].color[c] = (e + 2 + c < n) ? p[e + 2 + c] : 0;
        }
    }
}

void DecodeJpaBlock(JpaBlock& block, const uint8_t* p, size_t n, uint8_t tdb1Num)
{
    switch (block.kind) {
    case JpaBlockKind::Bem1: {
        auto& b = block.bem1;
        BeCursor r(p, n);
        b.flags = r.U32();
        b.resUserWork = r.U32();
        for (float& v : b.emitterScale) v = r.F32();
        for (float& v : b.emitterTranslate) v = r.F32();
        for (float& v : b.emitterDirection) v = r.F32();
        b.initialVelOmni = r.F32();
        b.initialVelAxis = r.F32();
        b.initialVelRndm = r.F32();
        b.initialVelDir = r.F32();
        b.spread = r.F32();
        b.initialVelRatio = r.F32();
        b.rate = r.F32();
        b.rateRndm = r.F32();
        b.lifeTimeRndm = r.F32();
        b.volumeSweep = r.F32();
        b.volumeMinRad = r.F32();
        b.airResist = r.F32();
        b.momentRndm = r.F32();
        for (int16_t& v : b.emitterRot) v = r.S16();
        b.maxFrame = r.S16();
        b.startFrame = r.S16();
        b.lifeTime = r.S16();
        b.volumeSize = r.U16();
        b.divNumber = r.U16();
        b.rateStep = r.U8();
        for (uint8_t& v : b.padding) v = r.U8();
        break;
    }

    case JpaBlockKind::Bsp1: {
        auto& b = block.bsp1;
        BeCursor r(p, n);
        b.flags = r.U32();
        b.prmClrAnmOffset = r.S16();
        b.envClrAnmOffset = r.S16();
        b.baseSizeX = r.F32();
        b.baseSizeY = r.F32();
        b.blendModeCfg = r.U16();
        b.alphaCompareCfg = r.U8();
        b.alphaRef0 = r.U8();
        b.alphaRef1 = r.U8();
        b.zModeCfg = r.U8();
        b.texFlg = r.U8();
        b.texAnmKeyNum = r.U8();
        b.texIdx = r.U8();
        b.clrFlg = r.U8();
        b.prmAnmKeyNum = r.U8();
        b.envAnmKeyNum = r.U8();
        b.clrAnmFrmMax = r.S16();
        for (uint8_t& c : b.prmColor) c = r.U8();
        for (uint8_t& c : b.envColor) c = r.U8();
        b.anmRndm = r.U8();
        b.clrAnmRndmMask = r.U8();
        b.texAnmRndmMask = r.U8();
        for (uint8_t& c : b.headerPadding) c = r.U8();
        if ((b.flags & kBsp1TexCrdAnmFlag) != 0) {
            for (float& v : b.texCrdMtxAnm) v = r.F32();
        }
        ReadColorAnmTable(p, n, b.prmClrAnmOffset, b.prmAnmKeyNum, b.prmClrAnm);
        ReadColorAnmTable(p, n, b.envClrAnmOffset, b.envAnmKeyNum, b.envClrAnm);
        break;
    }

    case JpaBlockKind::Esp1: {
        auto& b = block.esp1;
        BeCursor r(p, n);
        b.flags = r.U32();
        b.scaleInTiming = r.F32();
        b.scaleOutTiming = r.F32();
        b.scaleInValueX = r.F32();
        b.scaleOutValueX = r.F32();
        b.scaleInValueY = r.F32();
        b.scaleOutValueY = r.F32();
        b.scaleOutRandom = r.F32();
        b.scaleAnmCycleX = r.S16();
        b.scaleAnmCycleY = r.S16();
        b.alphaInTiming = r.F32();
        b.alphaOutTiming = r.F32();
        b.alphaInValue = r.F32();
        b.alphaBaseValue = r.F32();
        b.alphaOutValue = r.F32();
        b.alphaWaveFrequency = r.F32();
        b.alphaWaveRandom = r.F32();
        b.alphaWaveAmplitude = r.F32();
        b.rotateAngle = r.F32();
        b.rotateAngleRandom = r.F32();
        b.rotateSpeed = r.F32();
        b.rotateSpeedRandom = r.F32();
        b.rotateDirection = r.F32();
        break;
    }

    case JpaBlockKind::Ssp1: {
        auto& b = block.ssp1;
        BeCursor r(p, n);
        b.flags = r.U32();
        b.posRndm = r.F32();
        b.baseVel = r.F32();
        b.baseVelRndm = r.F32();
        b.velInfRate = r.F32();
        b.gravity = r.F32();
        b.scaleX = r.F32();
        b.scaleY = r.F32();
        b.inheritScale = r.F32();
        b.inheritAlpha = r.F32();
        b.inheritRGB = r.F32();
        for (uint8_t& c : b.prmColor) c = r.U8();
        for (uint8_t& c : b.envColor) c = r.U8();
        b.timing = r.F32();
        b.life = r.S16();
        b.rate = r.S16();
        b.step = r.U8();
        b.texIdx = r.U8();
        b.rotSpeed = r.S16();
        break;
    }

    case JpaBlockKind::Etx1: {
        auto& b = block.etx1;
        BeCursor r(p, n);
        b.flags = r.U32();
        for (auto& row : b.indTexMtx) {
            for (float& v : row) v = r.F32();
        }
        b.expScale = static_cast<int8_t>(r.U8());
        b.indTexIdx = static_cast<int8_t>(r.U8());
        b.secTexIdx = static_cast<int8_t>(r.U8());
        b.padding = r.U8();
        break;
    }

    case JpaBlockKind::Fld1: {
        auto& b = block.fld1;
        BeCursor r(p, n);
        b.flags = r.U32();
        for (float& v : b.pos) v = r.F32();
        for (float& v : b.dir) v = r.F32();
        b.mag = r.F32();
        b.magRndm = r.F32();
        b.val1 = r.F32();
        b.fadeInTime = r.F32();
        b.fadeOutTime = r.F32();
        b.enTime = r.F32();
        b.disTime = r.F32();
        b.cycle = r.U8();
        for (uint8_t& v : b.padding) v = r.U8();
        break;
    }

    case JpaBlockKind::Kfa1: {
        auto& b = block.kfa1;
        BeCursor r(p, n);
        b.keyType = r.U8();
        b.keyNum = r.U8();
        b.field0A = r.U8();
        b.isLoop = r.U8();
        b.keys.resize(b.keyNum);
        for (auto& key : b.keys) {
            for (float& v : key) v = r.F32();
        }
        break;
    }

    case JpaBlockKind::Tdb1: {
        auto& b = block.tdb1;
        const size_t count = std::min<size_t>(tdb1Num, n / 2);
        b.indices.resize(count);
        for (size_t i = 0; i < count; ++i) {
            b.indices[i] = static_cast<uint16_t>((static_cast<uint16_t>(p[i * 2]) << 8) | p[i * 2 + 1]);
        }
        const size_t used = count * 2;
        if (n > used) {
            b.padding.assign(p + used, p + n);
        }
        break;
    }

    case JpaBlockKind::Generic:
    default:
        break;
    }
}

void PutU8(std::vector<uint8_t>& v, uint8_t x) { v.push_back(x); }

void PutU16(std::vector<uint8_t>& v, uint16_t x)
{
    v.push_back(static_cast<uint8_t>(x & 0xFF));
    v.push_back(static_cast<uint8_t>((x >> 8) & 0xFF));
}

void PutU32(std::vector<uint8_t>& v, uint32_t x)
{
    for (int i = 0; i < 4; ++i) {
        v.push_back(static_cast<uint8_t>((x >> (8 * i)) & 0xFF));
    }
}

void PutF32(std::vector<uint8_t>& v, float f)
{
    uint32_t u = 0;
    std::memcpy(&u, &f, sizeof(u));
    PutU32(v, u);
}

void EncodeBem1(const JpaDynamicsBlock& b, std::vector<uint8_t>& v)
{
    PutU32(v, b.flags);
    PutU32(v, b.resUserWork);
    for (float f : b.emitterScale) PutF32(v, f);
    for (float f : b.emitterTranslate) PutF32(v, f);
    for (float f : b.emitterDirection) PutF32(v, f);
    PutF32(v, b.initialVelOmni);
    PutF32(v, b.initialVelAxis);
    PutF32(v, b.initialVelRndm);
    PutF32(v, b.initialVelDir);
    PutF32(v, b.spread);
    PutF32(v, b.initialVelRatio);
    PutF32(v, b.rate);
    PutF32(v, b.rateRndm);
    PutF32(v, b.lifeTimeRndm);
    PutF32(v, b.volumeSweep);
    PutF32(v, b.volumeMinRad);
    PutF32(v, b.airResist);
    PutF32(v, b.momentRndm);
    for (int16_t s : b.emitterRot) PutU16(v, static_cast<uint16_t>(s));
    PutU16(v, static_cast<uint16_t>(b.maxFrame));
    PutU16(v, static_cast<uint16_t>(b.startFrame));
    PutU16(v, static_cast<uint16_t>(b.lifeTime));
    PutU16(v, b.volumeSize);
    PutU16(v, b.divNumber);
    PutU8(v, b.rateStep);
    for (uint8_t p : b.padding) PutU8(v, p);
}

void EncodeBsp1(const JpaBaseShapeBlock& b, std::vector<uint8_t>& v, size_t maxPayload)
{
    PutU32(v, b.flags);
    PutU16(v, static_cast<uint16_t>(b.prmClrAnmOffset));
    PutU16(v, static_cast<uint16_t>(b.envClrAnmOffset));
    PutF32(v, b.baseSizeX);
    PutF32(v, b.baseSizeY);
    PutU16(v, b.blendModeCfg);
    PutU8(v, b.alphaCompareCfg);
    PutU8(v, b.alphaRef0);
    PutU8(v, b.alphaRef1);
    PutU8(v, b.zModeCfg);
    PutU8(v, b.texFlg);
    PutU8(v, b.texAnmKeyNum);
    PutU8(v, b.texIdx);
    PutU8(v, b.clrFlg);
    PutU8(v, b.prmAnmKeyNum);
    PutU8(v, b.envAnmKeyNum);
    PutU16(v, static_cast<uint16_t>(b.clrAnmFrmMax));
    for (uint8_t c : b.prmColor) PutU8(v, c);
    for (uint8_t c : b.envColor) PutU8(v, c);
    PutU8(v, b.anmRndm);
    PutU8(v, b.clrAnmRndmMask);
    PutU8(v, b.texAnmRndmMask);
    for (uint8_t c : b.headerPadding) PutU8(v, c);

    if ((b.flags & kBsp1TexCrdAnmFlag) != 0) {
        for (float f : b.texCrdMtxAnm) PutF32(v, f);
    }

    auto placeTable = [&](int16_t offset, const std::vector<JpaColorAnmKey>& table) {
        if (offset <= 0 || table.empty()) {
            return;
        }
        const size_t base = static_cast<size_t>(offset) - kJpaBlockHeaderSize;
        if (base + table.size() * 6 > maxPayload) {
            return;
        }
        if (v.size() < base + table.size() * 6) {
            v.resize(base + table.size() * 6, 0);
        }
        for (size_t i = 0; i < table.size(); ++i) {
            const size_t e = base + i * 6;
            const uint16_t idx = static_cast<uint16_t>(table[i].index);
            v[e + 0] = static_cast<uint8_t>(idx & 0xFF);
            v[e + 1] = static_cast<uint8_t>((idx >> 8) & 0xFF);
            for (size_t c = 0; c < 4; ++c) {
                v[e + 2 + c] = table[i].color[c];
            }
        }
    };
    placeTable(b.prmClrAnmOffset, b.prmClrAnm);
    placeTable(b.envClrAnmOffset, b.envClrAnm);
}

void EncodeEsp1(const JpaExtraShapeBlock& b, std::vector<uint8_t>& v)
{
    PutU32(v, b.flags);
    PutF32(v, b.scaleInTiming);
    PutF32(v, b.scaleOutTiming);
    PutF32(v, b.scaleInValueX);
    PutF32(v, b.scaleOutValueX);
    PutF32(v, b.scaleInValueY);
    PutF32(v, b.scaleOutValueY);
    PutF32(v, b.scaleOutRandom);
    PutU16(v, static_cast<uint16_t>(b.scaleAnmCycleX));
    PutU16(v, static_cast<uint16_t>(b.scaleAnmCycleY));
    PutF32(v, b.alphaInTiming);
    PutF32(v, b.alphaOutTiming);
    PutF32(v, b.alphaInValue);
    PutF32(v, b.alphaBaseValue);
    PutF32(v, b.alphaOutValue);
    PutF32(v, b.alphaWaveFrequency);
    PutF32(v, b.alphaWaveRandom);
    PutF32(v, b.alphaWaveAmplitude);
    PutF32(v, b.rotateAngle);
    PutF32(v, b.rotateAngleRandom);
    PutF32(v, b.rotateSpeed);
    PutF32(v, b.rotateSpeedRandom);
    PutF32(v, b.rotateDirection);
}

void EncodeSsp1(const JpaChildShapeBlock& b, std::vector<uint8_t>& v)
{
    PutU32(v, b.flags);
    PutF32(v, b.posRndm);
    PutF32(v, b.baseVel);
    PutF32(v, b.baseVelRndm);
    PutF32(v, b.velInfRate);
    PutF32(v, b.gravity);
    PutF32(v, b.scaleX);
    PutF32(v, b.scaleY);
    PutF32(v, b.inheritScale);
    PutF32(v, b.inheritAlpha);
    PutF32(v, b.inheritRGB);
    for (uint8_t c : b.prmColor) PutU8(v, c);
    for (uint8_t c : b.envColor) PutU8(v, c);
    PutF32(v, b.timing);
    PutU16(v, static_cast<uint16_t>(b.life));
    PutU16(v, static_cast<uint16_t>(b.rate));
    PutU8(v, b.step);
    PutU8(v, b.texIdx);
    PutU16(v, static_cast<uint16_t>(b.rotSpeed));
}

void EncodeEtx1(const JpaExTexShapeBlock& b, std::vector<uint8_t>& v)
{
    PutU32(v, b.flags);
    for (const auto& row : b.indTexMtx) {
        for (float f : row) PutF32(v, f);
    }
    PutU8(v, static_cast<uint8_t>(b.expScale));
    PutU8(v, static_cast<uint8_t>(b.indTexIdx));
    PutU8(v, static_cast<uint8_t>(b.secTexIdx));
    PutU8(v, b.padding);
}

void EncodeFld1(const JpaFieldBlock& b, std::vector<uint8_t>& v)
{
    PutU32(v, b.flags);
    for (float f : b.pos) PutF32(v, f);
    for (float f : b.dir) PutF32(v, f);
    PutF32(v, b.mag);
    PutF32(v, b.magRndm);
    PutF32(v, b.val1);
    PutF32(v, b.fadeInTime);
    PutF32(v, b.fadeOutTime);
    PutF32(v, b.enTime);
    PutF32(v, b.disTime);
    PutU8(v, b.cycle);
    for (uint8_t p : b.padding) PutU8(v, p);
}

void EncodeKfa1(const JpaKeyBlock& b, std::vector<uint8_t>& v)
{
    PutU8(v, b.keyType);
    PutU8(v, b.keyNum);
    PutU8(v, b.field0A);
    PutU8(v, b.isLoop);
    for (const auto& key : b.keys) {
        for (float f : key) PutF32(v, f);
    }
}

void EncodeTdb1(const JpaTextureIndexBlock& b, std::vector<uint8_t>& v)
{
    for (uint16_t idx : b.indices) {
        PutU16(v, idx);
    }
    for (uint8_t p : b.padding) {
        PutU8(v, p);
    }
}

void EncodeJpaBlock(const JpaBlock& block, std::vector<uint8_t>& out, size_t maxPayload)
{
    switch (block.kind) {
    case JpaBlockKind::Bem1: EncodeBem1(block.bem1, out); break;
    case JpaBlockKind::Bsp1: EncodeBsp1(block.bsp1, out, maxPayload); break;
    case JpaBlockKind::Esp1: EncodeEsp1(block.esp1, out); break;
    case JpaBlockKind::Ssp1: EncodeSsp1(block.ssp1, out); break;
    case JpaBlockKind::Etx1: EncodeEtx1(block.etx1, out); break;
    case JpaBlockKind::Fld1: EncodeFld1(block.fld1, out); break;
    case JpaBlockKind::Kfa1: EncodeKfa1(block.kfa1, out); break;
    case JpaBlockKind::Tdb1: EncodeTdb1(block.tdb1, out); break;
    case JpaBlockKind::Generic:
    default: break;
    }
}

std::vector<uint8_t> BuildJpaBlockPayload(const JpaBlock& block)
{
    std::vector<uint8_t> out;
    if (block.kind == JpaBlockKind::Generic) {
        out = block.generic.data;
    } else {
        const size_t target = (block.size >= kJpaBlockHeaderSize) ? (block.size - kJpaBlockHeaderSize) : 0;
        EncodeJpaBlock(block, out, target);
    }

    if (block.size >= kJpaBlockHeaderSize) {
        const size_t target = block.size - kJpaBlockHeaderSize;
        if (out.size() > target) {
            out.resize(target);
        } else if (out.size() < target) {
            out.resize(target, 0);
        }
    }
    return out;
}

void SwapResTimgInPlace(uint8_t* data, size_t size)
{
    if (data == nullptr || size < kResTimgSize) return;

    std::swap(data[0x02], data[0x03]);
    std::swap(data[0x04], data[0x05]);
    std::swap(data[0x0A], data[0x0B]);
    std::swap(data[0x0C], data[0x0F]);
    std::swap(data[0x0D], data[0x0E]);
    std::swap(data[0x1A], data[0x1B]);
    std::swap(data[0x1C], data[0x1F]);
    std::swap(data[0x1D], data[0x1E]);
}

JpaBlock ReadJpaBlock(esfa::binary::Reader& reader, uint8_t tdb1Num)
{
    JpaBlock block;
    block.tag = reader.ReadUInt32();
    block.size = reader.ReadUInt32();

    const uint32_t payloadSize = (block.size >= kJpaBlockHeaderSize)
        ? static_cast<uint32_t>(block.size - kJpaBlockHeaderSize)
        : 0u;

    std::vector<uint8_t> payload(payloadSize);
    if (payloadSize > 0) {
        reader.Read(reinterpret_cast<char*>(payload.data()), static_cast<int32_t>(payloadSize));
    }

    block.kind = KindForTag(block.tag);
    if (block.kind == JpaBlockKind::Generic) {
        block.generic.tag = block.tag;
        block.generic.size = block.size;
        block.generic.data = std::move(payload);
    } else {
        DecodeJpaBlock(block, payload.data(), payload.size(), tdb1Num);
    }
    return block;
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseJpc(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 16) {
        throw std::runtime_error("JPC file size too small for header");
    }

    auto jpc = std::make_shared<gcesfa::formats::JpcFile>();

    // 1. Read Header
    jpc->magic = reader.ReadUInt32();
    if (jpc->magic != 0x4A504143 && jpc->magic != 0x4A50414E && jpc->magic != 0x4A504331) { // 'JPAC', 'JPAN', 'JPC1'
        throw std::runtime_error("ParseJpc: Invalid header signature, expected 'JPAC'/'JPAN'/'JPC1', got " +
                                 gcesfa::utils::FormatFourCC(jpc->magic));
    }
    jpc->version = reader.ReadUInt32();
    const uint16_t numParticles = reader.ReadUInt16();
    const uint16_t numTextures = reader.ReadUInt16();
    const uint32_t texOffset = reader.ReadUInt32();

    const bool isV1 = (jpc->version == 0x312D3030u); // '1-00'
    uint32_t currentOffset = isV1 ? 32 : 16;
    if (isV1) {
        // In JPAC1-00, header is 32 bytes (skip remaining 16 bytes of header)
        reader.Seek(32, esfa::stream::SeekOffsetType::Start);
    }

    // 2. Read Particles
    jpc->particles.reserve(numParticles);
    for (uint16_t p = 0; p < numParticles; ++p) {
        gcesfa::formats::JpaResource res;
        if (isV1) {
            // Read 0x20-byte JEFF header
            res.rawHeader.resize(0x20);
            reader.Read(reinterpret_cast<char*>(res.rawHeader.data()), 0x20);

            // In JEFFjpa1:
            // 0x00..0x03: 'JEFF'
            // 0x04..0x07: 'jpa1'
            // 0x08..0x0B: flags / padding
            // 0x0C..0x0F: numBlocks (u32)
            // 0x10..0x11: resourceId (u16)
            res.numBlocks = static_cast<uint16_t>((static_cast<uint16_t>(res.rawHeader[0x0E]) << 8) | static_cast<uint16_t>(res.rawHeader[0x0F]));
            res.resourceId = static_cast<uint16_t>((static_cast<uint16_t>(res.rawHeader[0x10]) << 8) | static_cast<uint16_t>(res.rawHeader[0x11]));
            res.tdb1Num = 1; // default for V1
            currentOffset += 0x20;
        } else {
            res.resourceId = reader.ReadUInt16();
            res.numBlocks = reader.ReadUInt16();
            res.fieldBlockNum = reader.ReadUByte();
            res.keyBlockNum = reader.ReadUByte();
            res.tdb1Num = reader.ReadUByte();
            res.padding = reader.ReadUByte();
            currentOffset += 8;
        }

        res.blocks.reserve(res.numBlocks);
        for (uint16_t b = 0; b < res.numBlocks; ++b) {
            res.blocks.push_back(ReadJpaBlock(reader, res.tdb1Num));
        }

        jpc->particles.push_back(std::move(res));
    }

    // 3. Read Textures
    if (isV1) {
        // In JPAC1-00, textures follow immediately after particles (or texOffset if specified)
        if (texOffset == 0) {
            texOffset = currentOffset;
        }
    }

    if (texOffset > 0 && texOffset < meta.size && numTextures > 0) {
        reader.Seek(texOffset, esfa::stream::SeekOffsetType::Start);
        jpc->textures.reserve(numTextures);

        for (uint16_t t = 0; t < numTextures; ++t) {
            gcesfa::formats::JpcTexture tex;
            tex.tag = reader.ReadUInt32();
            tex.size = reader.ReadUInt32();
            tex.flags = reader.ReadUInt32();

            char nameBuf[21] = {0};
            reader.Read(nameBuf, 20);
            nameBuf[20] = '\0';
            tex.name = nameBuf;

            uint32_t payloadSize = 0;
            if (tex.size >= 32) {
                payloadSize = tex.size - 32;
            }

            tex.data.resize(payloadSize);
            if (payloadSize > 0) {
                reader.Read(reinterpret_cast<char*>(tex.data.data()), static_cast<int32_t>(payloadSize));
                SwapResTimgInPlace(tex.data.data(), payloadSize);
            }

            jpc->textures.push_back(std::move(tex));
        }
    }

    return jpc;
}

void ExportJpc(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto jpc = std::static_pointer_cast<gcesfa::formats::JpcFile>(asset);
    const bool isV1 = (jpc->version == 0x312D3030u); // '1-00'

    writer.SetEndianness(esfa::bit::Endianness::Native);

    // 1. Encode all sub-blocks and compute the particle section size.
    std::vector<std::vector<std::vector<uint8_t>>> encodedParticles;
    encodedParticles.reserve(jpc->particles.size());

    uint32_t particleBytes = isV1 ? 32 : 16; // File header size
    for (const auto& res : jpc->particles) {
        std::vector<std::vector<uint8_t>> encodedBlocks;
        encodedBlocks.reserve(res.blocks.size());
        particleBytes += isV1 ? 32 : 8; // JPA resource header
        for (const auto& block : res.blocks) {
            std::vector<uint8_t> payload = BuildJpaBlockPayload(block);
            particleBytes += 8 + static_cast<uint32_t>(payload.size());
            encodedBlocks.push_back(std::move(payload));
        }
        encodedParticles.push_back(std::move(encodedBlocks));
    }

    uint32_t texOffset = isV1 ? 0 : Align32(particleBytes);

    // 2. Write Header
    WriteFourCC(writer, jpc->magic);
    WriteFourCC(writer, jpc->version);
    writer.Write(static_cast<uint16_t>(jpc->particles.size()));
    writer.Write(static_cast<uint16_t>(jpc->textures.size()));
    writer.Write(texOffset);

    if (isV1) {
        std::vector<char> pad16(16, 0);
        writer.Write(pad16.data(), pad16.size());
    }

    // 3. Write Particles
    for (size_t p = 0; p < jpc->particles.size(); ++p) {
        const auto& res = jpc->particles[p];
        if (isV1) {
            if (!res.rawHeader.empty()) {
                writer.Write(reinterpret_cast<char*>(const_cast<uint8_t*>(res.rawHeader.data())), res.rawHeader.size());
            } else {
                std::vector<char> defHdr(32, 0);
                writer.Write(defHdr.data(), defHdr.size());
            }
        } else {
            writer.Write(res.resourceId);
            writer.Write(static_cast<uint16_t>(res.blocks.size()));
            writer.Write(res.fieldBlockNum);
            writer.Write(res.keyBlockNum);
            writer.Write(res.tdb1Num);
            writer.Write(res.padding);
        }

        for (size_t b = 0; b < res.blocks.size(); ++b) {
            const auto& payload = encodedParticles[p][b];
            WriteFourCC(writer, res.blocks[b].tag);
            writer.Write(static_cast<uint32_t>(8 + payload.size()));
            if (!payload.empty()) {
                WriteBytes(writer, payload.data(), payload.size());
            }
        }
    }

    // 4. Align to 32 bytes for the texture section (if needed in V2).
    if (!isV1 && texOffset > particleBytes) {
        std::vector<uint8_t> pad(texOffset - particleBytes, 0);
        WriteBytes(writer, pad.data(), pad.size());
    }

    // 5. Write Textures
    for (const auto& tex : jpc->textures) {
        WriteFourCC(writer, tex.tag);
        writer.Write(static_cast<uint32_t>(32 + tex.data.size()));
        writer.Write(tex.flags);

        char nameBuf[20] = {0};
        const size_t len = std::min(tex.name.size(), static_cast<size_t>(19));
        std::memcpy(nameBuf, tex.name.c_str(), len);
        WriteBytes(writer, nameBuf, 20);

        if (!tex.data.empty()) {
            WriteBytes(writer, tex.data.data(), tex.data.size());
        }
    }
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseJpa(
    esfa::binary::Reader& reader,
    const esfa::interface::AssetMeta& meta,
    std::any& /*ctx*/)
{
    reader.SetEndianness(esfa::bit::Endianness::Big);

    if (meta.size < 8) {
        throw std::runtime_error("JPA file size too small for header");
    }

    auto jpa = std::make_shared<gcesfa::formats::JpaFile>();
    auto& res = jpa->resource;

    res.resourceId = reader.ReadUInt16();
    res.numBlocks = reader.ReadUInt16();
    res.fieldBlockNum = reader.ReadUByte();
    res.keyBlockNum = reader.ReadUByte();
    res.tdb1Num = reader.ReadUByte();
    res.padding = reader.ReadUByte();

    res.blocks.reserve(res.numBlocks);
    for (uint16_t b = 0; b < res.numBlocks; ++b) {
        res.blocks.push_back(ReadJpaBlock(reader, res.tdb1Num));
    }

    return jpa;
}

void ExportJpa(
    esfa::binary::Writer& writer,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    std::any& /*ctx*/)
{
    auto jpa = std::static_pointer_cast<gcesfa::formats::JpaFile>(asset);
    const auto& res = jpa->resource;

    writer.SetEndianness(esfa::bit::Endianness::Native);

    writer.Write(res.resourceId);
    writer.Write(static_cast<uint16_t>(res.blocks.size()));
    writer.Write(res.fieldBlockNum);
    writer.Write(res.keyBlockNum);
    writer.Write(res.tdb1Num);
    writer.Write(res.padding);

    for (const auto& block : res.blocks) {
        const std::vector<uint8_t> payload = BuildJpaBlockPayload(block);
        WriteFourCC(writer, block.tag);
        writer.Write(static_cast<uint32_t>(8 + payload.size()));
        if (!payload.empty()) {
            WriteBytes(writer, payload.data(), payload.size());
        }
    }
}

} // namespace

namespace gcesfa::formats {

void RegisterJpc(esfa::interface::Registry& registry)
{
    registry.RegisterReader("jpc", ParseJpc);
    registry.RegisterWriter("jpc", ExportJpc);
}

void RegisterJpa(esfa::interface::Registry& registry)
{
    registry.RegisterReader("jpa", ParseJpa);
    registry.RegisterWriter("jpa", ExportJpa);
}

} // namespace gcesfa::formats
