#pragma once

/**
 * @file wsys.hpp
 *
 * In place byte swapper for the JAudio2 WSYS wave system blob, which a .baa archive
 * carries at a baked in offset, so the swap is size preserving and only changes the
 * byte order of scalar fields. Every internal reference is a byte offset from the
 * start of the blob and stays numerically valid.
 *
 * Fields the parser declares as byte arrays are left alone, which covers the .aw file
 * name and the 'SCNE' and 'C-DF' tags. The 'WSYS', 'WINF' and 'WBCT' tags are declared
 * as u32 and compared against multi-character literals, so they are swapped like any
 * other scalar.
 *
 * References:
 *  - JSystem JAudio2 (JASWSParser.cpp, JASWSParser.h)
 *
 * All multi-byte integers in file streams are big-endian.
 */

#include <cstddef>
#include <cstdint>

namespace gcesfa::formats {

constexpr uint32_t kWsysMagic = 0x57535953u; ///< Magic identifier 'WSYS' (0x57535953)

// WSYS File Header (0x18 bytes).
struct WsysHeader {
    uint32_t magic = 0;                     ///< Magic identifier 'WSYS'
    uint32_t size = 0;                      ///< Total blob size in bytes
    uint32_t id = 0;                        ///< Wave system identifier
    uint32_t waveTableSize = 0;             ///< Wave table size
    uint32_t archiveBankOffset = 0;         ///< Byte offset of the wave archive bank
    uint32_t ctrlGroupOffset = 0;           ///< Byte offset of the control group
};

// WSYS Wave Archive Bank (0x08 bytes), followed by one archive offset per archive.
struct WsysWaveArchiveBank {
    uint32_t magic = 0;                     ///< Magic identifier 'WINF'
    uint32_t archiveCount = 0;              ///< Number of wave archives
};

// WSYS Wave Archive (0x74 bytes), followed by one wave offset per wave.
struct WsysWaveArchive {
    char name[0x70] = {0};                  ///< Name of the .aw file holding the samples, not byte order sensitive
    uint32_t waveCount = 0;                 ///< Number of waves in this archive
};

// WSYS Wave Record (0x24 bytes).
struct WsysWave {
    uint8_t unknown00 = 0;                  ///< Unused leading byte
    uint8_t format = 0;                     ///< Sample encoding format
    uint8_t baseKey = 0;                    ///< Base key the sample is tuned to
    uint8_t padding = 0;                    ///< Alignment padding
    float sampleRate = 0.0f;                ///< Sample rate in hertz
    uint32_t awStart = 0;                   ///< Start offset of the sample data in the .aw file
    uint32_t awEnd = 0;                     ///< End offset of the sample data in the .aw file
    uint32_t loopFlags = 0;                 ///< Loop enable flags
    uint32_t loopStart = 0;                 ///< Loop start sample
    uint32_t loopEnd = 0;                   ///< Loop end sample
    uint32_t sampleCount = 0;               ///< Total sample count
    int16_t lastPredictor = 0;              ///< Last ADPCM sample predictor
    int16_t penultimatePredictor = 0;       ///< Penultimate ADPCM sample predictor
};

// WSYS Control Group (0x0C bytes), followed by one scene offset per group.
struct WsysCtrlGroup {
    uint32_t magic = 0;                     ///< Magic identifier 'WBCT'
    uint32_t unknown04 = 0;                 ///< Unused header word
    uint32_t groupCount = 0;                ///< Number of control scenes
};

// WSYS Control Scene (0x10 bytes).
struct WsysCtrlScene {
    uint8_t tag[0x0C] = {0};                ///< 'SCNE' magic and two unknown words, read as bytes and never reordered
    uint32_t ctrlOffset = 0;                ///< Byte offset of the control record
};

// WSYS Control Record (0x08 bytes), followed by one control wave offset per wave.
struct WsysCtrl {
    uint8_t tag[4] = {0};                   ///< 'C-DF' magic, read as bytes and never reordered
    uint32_t waveCount = 0;                 ///< Number of control waves
};

// WSYS Control Wave Record (0x04 bytes).
struct WsysCtrlWave {
    uint32_t waveIndex = 0;                 ///< Wave table index, carried in the low half of the word
};

/// Swaps every scalar field of an embedded WSYS blob in place without changing its size.
/// Throws std::runtime_error on a bad magic or any access that would leave the blob.
void SwapWsysInPlace(uint8_t* data, size_t size, bool dataIsBigEndian = true);

} // namespace gcesfa::formats
