#pragma once

/**
 * @file bms.hpp
 *
 * Reader for the JAudio2 BMS sequence format.
 *
 * References:
 *  - JSystem JAudio2 (JASSeqParser.cpp, JASSeqParser.h)
 */

#include <cstddef>
#include <cstdint>
#include <vector>

#include "esfa/interface/asset.hpp"
#include "esfa/interface/registry.hpp"

namespace gcesfa::formats {

// GameCube JAS command.
struct JasCommandInfo {
    uint8_t argCount = 0;                   ///< Number of arguments
    uint16_t argTypes = 0;                  ///< Two-bit argument types
};

/// Command metadata.
const JasCommandInfo* FindJasCommand(uint8_t opcode);

// Top-Level Asset Representation for .bms sequences.
class BmsFile : public esfa::interface::ParsedAsset {
public:
    std::vector<uint8_t> bytes;             ///< Sequence byte stream
};

void RegisterBms(esfa::interface::Registry& registry);

} // namespace gcesfa::formats
