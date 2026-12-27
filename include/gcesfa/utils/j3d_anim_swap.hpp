#pragma once

#include "gcesfa/utils/writer_utils.hpp"

namespace gcesfa::utils {

inline void SwapResNTAB(uint8_t* p, uint32_t size) {
    if (size < 4) return;
    uint16_t entryNum = Swap16(*reinterpret_cast<uint16_t*>(p));
    *reinterpret_cast<uint16_t*>(p) = entryNum;
    *reinterpret_cast<uint16_t*>(p + 2) = Swap16(*reinterpret_cast<uint16_t*>(p + 2));
    for (uint16_t i = 0; i < entryNum; ++i) {
        if (4 + (i + 1) * 4 > size) break;
        uint16_t* entry = reinterpret_cast<uint16_t*>(p + 4 + i * 4);
        entry[0] = Swap16(entry[0]);
        entry[1] = Swap16(entry[1]);
    }
}

inline void SwapPAK1(uint8_t* payload, uint32_t payloadSize) {
    if (payloadSize < 0x2C) return;

    uint16_t frameMax = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x04));
    uint16_t updateMatNum = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x06));
    uint16_t rCount = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x08));
    uint16_t gCount = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x0A));
    uint16_t bCount = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x0C));
    uint16_t aCount = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x0E));

    uint32_t tableOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x10));
    uint32_t matIdOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x14));
    uint32_t nameTabOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x18));
    uint32_t rValOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x1C));
    uint32_t gValOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x20));
    uint32_t bValOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x24));
    uint32_t aValOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x28));

    SwapArray16At(payload, payloadSize, tableOff, updateMatNum * 4 * 3);
    SwapArray16At(payload, payloadSize, matIdOff, updateMatNum);

    if (nameTabOff >= 8 && nameTabOff - 8 < payloadSize) {
        SwapResNTAB(payload + (nameTabOff - 8), payloadSize - (nameTabOff - 8));
    }

    SwapArray16At(payload, payloadSize, rValOff, rCount);
    SwapArray16At(payload, payloadSize, gValOff, gCount);
    SwapArray16At(payload, payloadSize, bValOff, bCount);
    SwapArray16At(payload, payloadSize, aValOff, aCount);

    *reinterpret_cast<uint16_t*>(payload + 0x04) = frameMax;
    *reinterpret_cast<uint16_t*>(payload + 0x06) = updateMatNum;
    *reinterpret_cast<uint16_t*>(payload + 0x08) = rCount;
    *reinterpret_cast<uint16_t*>(payload + 0x0A) = gCount;
    *reinterpret_cast<uint16_t*>(payload + 0x0C) = bCount;
    *reinterpret_cast<uint16_t*>(payload + 0x0E) = aCount;

    *reinterpret_cast<uint32_t*>(payload + 0x10) = tableOff;
    *reinterpret_cast<uint32_t*>(payload + 0x14) = matIdOff;
    *reinterpret_cast<uint32_t*>(payload + 0x18) = nameTabOff;
    *reinterpret_cast<uint32_t*>(payload + 0x1C) = rValOff;
    *reinterpret_cast<uint32_t*>(payload + 0x20) = gValOff;
    *reinterpret_cast<uint32_t*>(payload + 0x24) = bValOff;
    *reinterpret_cast<uint32_t*>(payload + 0x28) = aValOff;
}

inline void SwapTTK1(uint8_t* payload, uint32_t payloadSize) {
    if (payloadSize < 0x58) return;

    uint16_t frameMax = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x02));
    uint16_t updateMatNum = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x04));
    uint16_t scaleCount = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x06));
    uint16_t rotCount = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x08));
    uint16_t transCount = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x0A));

    uint32_t tableOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x0C));
    uint32_t matIdOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x10));
    uint32_t nameTab1Off = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x14));
    uint32_t texMtxIdOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x18));
    uint32_t unkOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x1C));
    uint32_t scaleValOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x20));
    uint32_t rotValOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x24));
    uint32_t transValOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x28));

    uint16_t matNum2 = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x2C));
    uint16_t scaleCount2 = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x2E));
    uint16_t rotCount2 = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x30));
    uint16_t transCount2 = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x32));

    uint32_t table2Off = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x34));
    uint32_t matId2Off = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x38));
    uint32_t nameTab2Off = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x3C));
    uint32_t texMtxId2Off = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x40));
    uint32_t center2Off = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x44));
    uint32_t scaleVal2Off = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x48));
    uint32_t rotVal2Off = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x4C));
    uint32_t transVal2Off = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x50));
    uint32_t texMtxCalcType = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x54));

    SwapArray16At(payload, payloadSize, tableOff, updateMatNum * 3 * 3);
    SwapArray16At(payload, payloadSize, matIdOff, updateMatNum / 3);

    if (nameTab1Off >= 8 && nameTab1Off - 8 < payloadSize) {
        SwapResNTAB(payload + (nameTab1Off - 8), payloadSize - (nameTab1Off - 8));
    }

    SwapArray32At(payload, payloadSize, unkOff, (updateMatNum / 3) * 3);
    SwapArray32At(payload, payloadSize, scaleValOff, scaleCount);
    SwapArray16At(payload, payloadSize, rotValOff, rotCount);
    SwapArray32At(payload, payloadSize, transValOff, transCount);

    if (nameTab2Off >= 8 && nameTab2Off - 8 < payloadSize) {
        SwapResNTAB(payload + (nameTab2Off - 8), payloadSize - (nameTab2Off - 8));
    }

    SwapArray16At(payload, payloadSize, table2Off, matNum2 * 3 * 3);
    SwapArray16At(payload, payloadSize, matId2Off, matNum2 / 3);

    SwapArray32At(payload, payloadSize, center2Off, (matNum2 / 3) * 3);
    SwapArray32At(payload, payloadSize, scaleVal2Off, scaleCount2);
    SwapArray16At(payload, payloadSize, rotVal2Off, rotCount2);
    SwapArray32At(payload, payloadSize, transVal2Off, transCount2);


    *reinterpret_cast<uint16_t*>(payload + 0x02) = frameMax;
    *reinterpret_cast<uint16_t*>(payload + 0x04) = updateMatNum;
    *reinterpret_cast<uint16_t*>(payload + 0x06) = scaleCount;
    *reinterpret_cast<uint16_t*>(payload + 0x08) = rotCount;
    *reinterpret_cast<uint16_t*>(payload + 0x0A) = transCount;

    *reinterpret_cast<uint32_t*>(payload + 0x0C) = tableOff;
    *reinterpret_cast<uint32_t*>(payload + 0x10) = matIdOff;
    *reinterpret_cast<uint32_t*>(payload + 0x14) = nameTab1Off;
    *reinterpret_cast<uint32_t*>(payload + 0x18) = texMtxIdOff;
    *reinterpret_cast<uint32_t*>(payload + 0x1C) = unkOff;
    *reinterpret_cast<uint32_t*>(payload + 0x20) = scaleValOff;
    *reinterpret_cast<uint32_t*>(payload + 0x24) = rotValOff;
    *reinterpret_cast<uint32_t*>(payload + 0x28) = transValOff;

    *reinterpret_cast<uint16_t*>(payload + 0x2C) = matNum2;
    *reinterpret_cast<uint16_t*>(payload + 0x2E) = scaleCount2;
    *reinterpret_cast<uint16_t*>(payload + 0x30) = rotCount2;
    *reinterpret_cast<uint16_t*>(payload + 0x32) = transCount2;

    *reinterpret_cast<uint32_t*>(payload + 0x34) = table2Off;
    *reinterpret_cast<uint32_t*>(payload + 0x38) = matId2Off;
    *reinterpret_cast<uint32_t*>(payload + 0x3C) = nameTab2Off;
    *reinterpret_cast<uint32_t*>(payload + 0x40) = texMtxId2Off;
    *reinterpret_cast<uint32_t*>(payload + 0x44) = center2Off;
    *reinterpret_cast<uint32_t*>(payload + 0x48) = scaleVal2Off;
    *reinterpret_cast<uint32_t*>(payload + 0x4C) = rotVal2Off;
    *reinterpret_cast<uint32_t*>(payload + 0x50) = transVal2Off;
    *reinterpret_cast<uint32_t*>(payload + 0x54) = texMtxCalcType;
}

inline void SwapANK1(uint8_t* payload, uint32_t payloadSize) {
    if (payloadSize < 0x1C) return;

    uint16_t frameMax = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x02));
    uint16_t jointNum = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x04));
    uint32_t scaleCount = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x08));

    uint32_t tableOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x0C));
    uint32_t scaleOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x10));
    uint32_t rotOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x14));
    uint32_t transOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x18));

    SwapArray16At(payload, payloadSize, tableOff, jointNum * 3 * 9);

    if (scaleOff >= 8 && rotOff > scaleOff && rotOff - 8 <= payloadSize) {
        SwapArray32At(payload, payloadSize, scaleOff, (rotOff - scaleOff) / 4);
    }

    if (rotOff >= 8 && transOff > rotOff && transOff - 8 <= payloadSize) {
        SwapArray16At(payload, payloadSize, rotOff, (transOff - rotOff) / 2);
    }

    if (transOff >= 8 && transOff - 8 < payloadSize) {
        SwapArray32At(payload, payloadSize, transOff, (payloadSize - (transOff - 8)) / 4);
    }

    *reinterpret_cast<uint16_t*>(payload + 0x02) = frameMax;
    *reinterpret_cast<uint16_t*>(payload + 0x04) = jointNum;
    *reinterpret_cast<uint32_t*>(payload + 0x08) = scaleCount;

    *reinterpret_cast<uint32_t*>(payload + 0x0C) = tableOff;
    *reinterpret_cast<uint32_t*>(payload + 0x10) = scaleOff;
    *reinterpret_cast<uint32_t*>(payload + 0x14) = rotOff;
    *reinterpret_cast<uint32_t*>(payload + 0x18) = transOff;
}

inline void SwapTRK1(uint8_t* payload, uint32_t payloadSize) {
    if (payloadSize < 0x50) return;

    uint16_t frameMax = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x02));
    uint16_t cRegMatNum = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x04));
    uint16_t kRegMatNum = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x06));
    uint16_t cCounts[4], kCounts[4];
    for (int i = 0; i < 4; ++i) {
        cCounts[i] = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x08 + i * 2));
        kCounts[i] = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x10 + i * 2));
    }

    uint32_t cRegTableOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x18));
    uint32_t kRegTableOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x1C));
    uint32_t cRegMatIdOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x20));
    uint32_t kRegMatIdOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x24));
    uint32_t cRegNameTabOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x28));
    uint32_t kRegNameTabOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x2C));
    uint32_t cValOffs[4], kValOffs[4];
    for (int i = 0; i < 4; ++i) {
        cValOffs[i] = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x30 + i * 4));
        kValOffs[i] = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x40 + i * 4));
    }

    SwapStridedArray16At(payload, payloadSize, cRegTableOff, cRegMatNum, 0x1C, 12);
    SwapStridedArray16At(payload, payloadSize, kRegTableOff, kRegMatNum, 0x1C, 12);

    SwapArray16At(payload, payloadSize, cRegMatIdOff, cRegMatNum);
    SwapArray16At(payload, payloadSize, kRegMatIdOff, kRegMatNum);

    if (cRegNameTabOff >= 8 && cRegNameTabOff - 8 < payloadSize) {
        SwapResNTAB(payload + (cRegNameTabOff - 8), payloadSize - (cRegNameTabOff - 8));
    }
    if (kRegNameTabOff >= 8 && kRegNameTabOff - 8 < payloadSize) {
        SwapResNTAB(payload + (kRegNameTabOff - 8), payloadSize - (kRegNameTabOff - 8));
    }

    for (int i = 0; i < 4; ++i) {
        SwapArray16At(payload, payloadSize, cValOffs[i], cCounts[i]);
        SwapArray16At(payload, payloadSize, kValOffs[i], kCounts[i]);
    }

    *reinterpret_cast<uint16_t*>(payload + 0x02) = frameMax;
    *reinterpret_cast<uint16_t*>(payload + 0x04) = cRegMatNum;
    *reinterpret_cast<uint16_t*>(payload + 0x06) = kRegMatNum;
    for (int i = 0; i < 4; ++i) {
        *reinterpret_cast<uint16_t*>(payload + 0x08 + i * 2) = cCounts[i];
        *reinterpret_cast<uint16_t*>(payload + 0x10 + i * 2) = kCounts[i];
    }

    *reinterpret_cast<uint32_t*>(payload + 0x18) = cRegTableOff;
    *reinterpret_cast<uint32_t*>(payload + 0x1C) = kRegTableOff;
    *reinterpret_cast<uint32_t*>(payload + 0x20) = cRegMatIdOff;
    *reinterpret_cast<uint32_t*>(payload + 0x24) = kRegMatIdOff;
    *reinterpret_cast<uint32_t*>(payload + 0x28) = cRegNameTabOff;
    *reinterpret_cast<uint32_t*>(payload + 0x2C) = kRegNameTabOff;
    for (int i = 0; i < 4; ++i) {
        *reinterpret_cast<uint32_t*>(payload + 0x30 + i * 4) = cValOffs[i];
        *reinterpret_cast<uint32_t*>(payload + 0x40 + i * 4) = kValOffs[i];
    }
}

inline void SwapTPT1(uint8_t* payload, uint32_t payloadSize) {
    if (payloadSize < 0x18) return;

    uint16_t frameMax = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x02));
    uint16_t updateMatNum = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x04));
    uint16_t valNum = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x06));

    uint32_t tableOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x08));
    uint32_t valOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x0C));
    uint32_t matIdOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x10));
    uint32_t nameTabOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x14));

    SwapStridedArray16At(payload, payloadSize, tableOff, updateMatNum, 8, 2);

    SwapArray16At(payload, payloadSize, valOff, valNum);
    SwapArray16At(payload, payloadSize, matIdOff, updateMatNum);

    if (nameTabOff >= 8 && nameTabOff - 8 < payloadSize) {
        SwapResNTAB(payload + (nameTabOff - 8), payloadSize - (nameTabOff - 8));
    }

    *reinterpret_cast<uint16_t*>(payload + 0x02) = frameMax;
    *reinterpret_cast<uint16_t*>(payload + 0x04) = updateMatNum;
    *reinterpret_cast<uint16_t*>(payload + 0x06) = valNum;

    *reinterpret_cast<uint32_t*>(payload + 0x08) = tableOff;
    *reinterpret_cast<uint32_t*>(payload + 0x0C) = valOff;
    *reinterpret_cast<uint32_t*>(payload + 0x10) = matIdOff;
    *reinterpret_cast<uint32_t*>(payload + 0x14) = nameTabOff;
}

inline void SwapVAF1(uint8_t* payload, uint32_t payloadSize) {
    if (payloadSize < 0x10) return;

    uint16_t frameMax = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x02));
    uint16_t count1 = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x04));
    uint16_t count2 = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x06));

    uint32_t tableOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x08));
    uint32_t valOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x0C));

    SwapArray16At(payload, payloadSize, tableOff, count1 * 2);

    *reinterpret_cast<uint16_t*>(payload + 0x02) = frameMax;
    *reinterpret_cast<uint16_t*>(payload + 0x04) = count1;
    *reinterpret_cast<uint16_t*>(payload + 0x06) = count2;

    *reinterpret_cast<uint32_t*>(payload + 0x08) = tableOff;
    *reinterpret_cast<uint32_t*>(payload + 0x0C) = valOff;
}

inline void SwapANF1(uint8_t* payload, uint32_t payloadSize) {
    if (payloadSize < 0x1C) return;

    uint16_t frameMax = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x02));
    uint16_t jointNum = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x04));

    uint32_t tableOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x0C));
    uint32_t scaleOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x10));
    uint32_t rotOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x14));
    uint32_t transOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x18));

    SwapArray16At(payload, payloadSize, tableOff, jointNum * 3 * 6);

    if (scaleOff >= 8 && rotOff > scaleOff && rotOff - 8 <= payloadSize) {
        SwapArray32At(payload, payloadSize, scaleOff, (rotOff - scaleOff) / 4);
    }

    if (rotOff >= 8 && transOff > rotOff && transOff - 8 <= payloadSize) {
        SwapArray16At(payload, payloadSize, rotOff, (transOff - rotOff) / 2);
    }

    if (transOff >= 8 && transOff - 8 < payloadSize) {
        SwapArray32At(payload, payloadSize, transOff, (payloadSize - (transOff - 8)) / 4);
    }

    *reinterpret_cast<uint16_t*>(payload + 0x02) = frameMax;
    *reinterpret_cast<uint16_t*>(payload + 0x04) = jointNum;

    *reinterpret_cast<uint32_t*>(payload + 0x0C) = tableOff;
    *reinterpret_cast<uint32_t*>(payload + 0x10) = scaleOff;
    *reinterpret_cast<uint32_t*>(payload + 0x14) = rotOff;
    *reinterpret_cast<uint32_t*>(payload + 0x18) = transOff;
}

inline void SwapCLK1(uint8_t* payload, uint32_t payloadSize) {
    if (payloadSize < 0x10) return;

    uint16_t frameMax = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x02));
    uint16_t clusterNum = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x04));
    uint16_t weightNum = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x06));

    uint32_t tableOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x08));
    uint32_t weightOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x0C));

    uint32_t tableEnd = (weightOff > tableOff && weightOff - 8 <= payloadSize) ? weightOff - 8 : payloadSize;
    if (tableOff >= 8 && tableOff - 8 < tableEnd) {
        SwapArray16At(payload, payloadSize, tableOff, (tableEnd - (tableOff - 8)) / 2);
    }

    if (weightOff >= 8 && weightOff - 8 < payloadSize) {
        SwapArray32At(payload, payloadSize, weightOff, (payloadSize - (weightOff - 8)) / 4);
    }

    *reinterpret_cast<uint16_t*>(payload + 0x02) = frameMax;
    *reinterpret_cast<uint16_t*>(payload + 0x04) = clusterNum;
    *reinterpret_cast<uint16_t*>(payload + 0x06) = weightNum;

    *reinterpret_cast<uint32_t*>(payload + 0x08) = tableOff;
    *reinterpret_cast<uint32_t*>(payload + 0x0C) = weightOff;
}

inline void SwapCLF1(uint8_t* payload, uint32_t payloadSize) {
    if (payloadSize < 0x10) return;

    uint16_t frameMax = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x02));
    uint16_t clusterNum = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x04));
    uint16_t weightNum = Swap16(*reinterpret_cast<uint16_t*>(payload + 0x06));

    uint32_t tableOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x08));
    uint32_t weightOff = Swap32(*reinterpret_cast<uint32_t*>(payload + 0x0C));

    uint32_t tableEnd = (weightOff > tableOff && weightOff - 8 <= payloadSize) ? weightOff - 8 : payloadSize;
    if (tableOff >= 8 && tableOff - 8 < tableEnd) {
        SwapArray16At(payload, payloadSize, tableOff, (tableEnd - (tableOff - 8)) / 2);
    }

    if (weightOff >= 8 && weightOff - 8 < payloadSize) {
        SwapArray32At(payload, payloadSize, weightOff, (payloadSize - (weightOff - 8)) / 4);
    }

    *reinterpret_cast<uint16_t*>(payload + 0x02) = frameMax;
    *reinterpret_cast<uint16_t*>(payload + 0x04) = clusterNum;
    *reinterpret_cast<uint16_t*>(payload + 0x06) = weightNum;

    *reinterpret_cast<uint32_t*>(payload + 0x08) = tableOff;
    *reinterpret_cast<uint32_t*>(payload + 0x0C) = weightOff;
}

} // namespace gcesfa::utils

namespace gcesfa::formats {
using namespace gcesfa::utils;
}
