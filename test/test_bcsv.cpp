#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "gcesfa/formats/scene/bcsv.hpp"
#include "test_utils.hpp"

namespace {

using namespace gcesfa::test;

void Require(bool cond, const char* msg) {
    if (!cond) {
        throw std::runtime_error(msg);
    }
}

std::vector<uint8_t> BuildSingleFieldBcsv(
    uint32_t hash, uint32_t mask, uint16_t offset, uint8_t shift, uint8_t type,
    uint32_t entrySize, const std::vector<uint8_t>& entryBytes,
    const std::vector<uint8_t>& trailing = {})
{
    std::vector<uint8_t> buf;
    const uint32_t entryCount = entryBytes.empty() ? 0u : static_cast<uint32_t>(entryBytes.size() / entrySize);
    PushU32BE(buf, entryCount);
    PushU32BE(buf, 1);
    PushU32BE(buf, 28);
    PushU32BE(buf, entrySize);

    PushU32BE(buf, hash);
    PushU32BE(buf, mask);
    PushU16BE(buf, offset);
    PushU8(buf, shift);
    PushU8(buf, type);

    PushBytes(buf, entryBytes.data(), entryBytes.size());
    PushBytes(buf, trailing.data(), trailing.size());
    return buf;
}

} // namespace

int main() {
    try {
        {
            std::vector<uint8_t> buf;
            constexpr uint32_t kFieldCount = 4;
            constexpr uint32_t kDataOffset = 16 + kFieldCount * 12;
            constexpr uint32_t kEntrySize = 44;
            PushU32BE(buf, 1);
            PushU32BE(buf, kFieldCount);
            PushU32BE(buf, kDataOffset);
            PushU32BE(buf, kEntrySize);

            PushU32BE(buf, 0x00001111); PushU32BE(buf, 0xFFFFFFFF); PushU16BE(buf, 0); PushU8(buf, 0); PushU8(buf, 0);
            PushU32BE(buf, 0x00002222); PushU32BE(buf, 0xFFFFFFFF); PushU16BE(buf, 4); PushU8(buf, 0); PushU8(buf, 6);
            PushU32BE(buf, 0x00003333); PushU32BE(buf, 0x0000FFFF); PushU16BE(buf, 8); PushU8(buf, 0); PushU8(buf, 4);
            PushU32BE(buf, 0x00004444); PushU32BE(buf, 0x00000000); PushU16BE(buf, 10); PushU8(buf, 0); PushU8(buf, 1);

            PushU32BE(buf, 42);
            PushU32BE(buf, 0);
            PushU16BE(buf, 7);
            for (int i = 0; i < 32; ++i) PushU8(buf, i == 0 ? static_cast<uint8_t>('x') : 0);
            PushU16BE(buf, 0);

            for (char c : std::string("entry")) {
                PushU8(buf, static_cast<uint8_t>(c));
            }
            PushU8(buf, 0);
            while (buf.size() % 32 != 0) {
                PushU8(buf, 0x40);
            }
            Require(gcesfa::formats::LooksLikeBcsv(buf.data(), buf.size()),
                    "valid BCSV with string table rejected");
        }

        {
            auto buf = BuildSingleFieldBcsv(0, 0, 0, 0, 0, 4, {0, 0, 0, 1});
            Require(!gcesfa::formats::LooksLikeBcsv(buf.data(), buf.size()),
                    "all-zero field item falsely accepted");
        }

        {
            std::vector<uint8_t> trail(64, 0x00);
            auto buf = BuildSingleFieldBcsv(0x11223344, 0xFFFFFFFF, 0, 0, 0, 4, {0, 0, 0, 1}, trail);
            Require(!gcesfa::formats::LooksLikeBcsv(buf.data(), buf.size()),
                    "excess trailing zeros without string table falsely accepted");
        }

        {
            // entriesEnd = 36 aligns up to 64; 0xAA inside the padding range is invalid
            auto buf = BuildSingleFieldBcsv(
                0x11223344, 0xFFFFFFFF, 0, 0, 0, 8,
                {0, 0, 0, 1, 0, 0, 0, 2}, {0x00, 0xAA, 0x00, 0x00});
            Require(!gcesfa::formats::LooksLikeBcsv(buf.data(), buf.size()),
                    "non-padding trailing byte falsely accepted");
        }

        {
            auto buf = BuildSingleFieldBcsv(0x11223344, 0xFFFFFFFF, 0, 32, 0, 4, {0, 0, 0, 1});
            Require(!gcesfa::formats::LooksLikeBcsv(buf.data(), buf.size()),
                    "LONG shift >= 32 falsely accepted");
        }

        {
            auto buf = BuildSingleFieldBcsv(0x11223344, 0xFFFFFFFF, 0, 1, 2, 4, {0, 0, 0, 0});
            Require(!gcesfa::formats::LooksLikeBcsv(buf.data(), buf.size()),
                    "FLOAT non-zero shift falsely accepted");
        }

        {
            auto buf = BuildSingleFieldBcsv(0x11223344, 0xFFFFFFFF, 0, 1, 6, 4, {0, 0, 0, 0}, {'a', 0});
            Require(!gcesfa::formats::LooksLikeBcsv(buf.data(), buf.size()),
                    "STRING_PTR non-zero shift falsely accepted");
        }

        {
            auto buf = BuildSingleFieldBcsv(0x11223344, 0xFFFF, 0, 16, 4, 4, {0, 1, 0, 0});
            Require(!gcesfa::formats::LooksLikeBcsv(buf.data(), buf.size()),
                    "SHORT shift >= 16 falsely accepted");
        }

        {
            auto buf = BuildSingleFieldBcsv(0x11223344, 0xFFFF, 1, 0, 4, 4, {0, 1, 0, 0});
            Require(!gcesfa::formats::LooksLikeBcsv(buf.data(), buf.size()),
                    "misaligned SHORT field falsely accepted");
        }

        {
            auto buf = BuildSingleFieldBcsv(0x11223344, 0xFF, 0, 8, 5, 4, {1, 0, 0, 0});
            Require(!gcesfa::formats::LooksLikeBcsv(buf.data(), buf.size()),
                    "CHAR shift >= 8 falsely accepted");
        }

        {
            std::vector<uint8_t> entry(32, 0);
            auto buf = BuildSingleFieldBcsv(0x11223344, 0, 0, 1, 1, 32, entry);
            Require(!gcesfa::formats::LooksLikeBcsv(buf.data(), buf.size()),
                    "STRING32 non-zero shift falsely accepted");
        }

        {
            auto buf = BuildSingleFieldBcsv(0x11223344, 0xFFFFFFFF, 2, 0, 2, 8, {0, 0, 0, 0, 0, 0, 0, 0});
            Require(!gcesfa::formats::LooksLikeBcsv(buf.data(), buf.size()),
                    "misaligned FLOAT field falsely accepted");
        }

        {
            auto buf = BuildSingleFieldBcsv(0x55667788, 0xFFFFFFFF, 0, 0, 6, 4, {0, 0, 0x03, 0xE7}, {'a', 0});
            Require(!gcesfa::formats::LooksLikeBcsv(buf.data(), buf.size()),
                    "out-of-bounds string pointer falsely accepted");
        }

        {
            auto buf = BuildSingleFieldBcsv(0x55667788, 0xFFFFFFFF, 0, 0, 6, 4, {0, 0, 0, 0}, {'a', 'b', 'c', 'd'});
            Require(!gcesfa::formats::LooksLikeBcsv(buf.data(), buf.size()),
                    "unterminated string table entry falsely accepted");
        }

        {
            auto buf = BuildSingleFieldBcsv(0x55667788, 0xFFFFFFFF, 0, 0, 6, 4, {0, 0, 0, 0});
            Require(!gcesfa::formats::LooksLikeBcsv(buf.data(), buf.size()),
                    "missing string table with STRING_PTR field falsely accepted");
        }

        std::cout << "test_bcsv: passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "test_bcsv failed: " << e.what() << "\n";
        return 1;
    }
}
