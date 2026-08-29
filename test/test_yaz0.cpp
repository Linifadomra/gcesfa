#include <cassert>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "gcesfa/compression/yaz0.hpp"

namespace {

void TestDetection() {
    std::vector<uint8_t> validHeader = {'Y', 'a', 'z', '0', 0, 0, 0, 10, 0, 0, 0, 0, 0, 0, 0, 0};
    assert(gcesfa::compression::IsYaz0(validHeader));
    assert(gcesfa::compression::Yaz0DecompressedSize(validHeader) == 10);

    std::vector<uint8_t> invalidHeader = {'R', 'A', 'R', 'C', 0, 0, 0, 10};
    assert(!gcesfa::compression::IsYaz0(invalidHeader));

    bool threw = false;
    try {
        gcesfa::compression::Yaz0DecompressedSize(invalidHeader);
    } catch (const std::runtime_error&) {
        threw = true;
    }
    assert(threw);
}

void TestDecompressLiterals() {
    std::string text = "Hello Yaz0 Compression World!";
    std::vector<uint8_t> compressed;
    compressed.push_back('Y');
    compressed.push_back('a');
    compressed.push_back('z');
    compressed.push_back('0');

    uint32_t decSize = static_cast<uint32_t>(text.size());
    compressed.push_back(static_cast<uint8_t>((decSize >> 24) & 0xFF));
    compressed.push_back(static_cast<uint8_t>((decSize >> 16) & 0xFF));
    compressed.push_back(static_cast<uint8_t>((decSize >> 8) & 0xFF));
    compressed.push_back(static_cast<uint8_t>(decSize & 0xFF));
    for (int i = 0; i < 8; ++i) {
        compressed.push_back(0);
    }

    size_t pos = 0;
    while (pos < text.size()) {
        compressed.push_back(0xFF); // all 8 bits set: all 8 are literal bytes
        for (size_t i = 0; i < 8; ++i) {
            if (pos < text.size()) {
                compressed.push_back(static_cast<uint8_t>(text[pos++]));
            } else {
                compressed.push_back(0);
            }
        }
    }

    auto decompressed = gcesfa::compression::DecompressYaz0(compressed);
    std::string result(decompressed.begin(), decompressed.end());
    assert(result == text);
}

void TestDecompressBackreference() {
    // Repeated pattern: "ABCDABCDABCDABCD" (16 bytes)
    std::string text = "ABCDABCDABCDABCD";
    std::vector<uint8_t> compressed;
    compressed.push_back('Y');
    compressed.push_back('a');
    compressed.push_back('z');
    compressed.push_back('0');

    uint32_t decSize = 16;
    compressed.push_back(0);
    compressed.push_back(0);
    compressed.push_back(0);
    compressed.push_back(static_cast<uint8_t>(decSize));
    for (int i = 0; i < 8; ++i) {
        compressed.push_back(0);
    }

    // 0b11110000 = 0xF0
    compressed.push_back(0xF0);
    compressed.push_back('A');
    compressed.push_back('B');
    compressed.push_back('C');
    compressed.push_back('D');

    // b1 = (count << 4) | (dist >> 8) = (10 << 4) | 0 = 0xA0
    // b2 = dist & 0xFF = 0x03
    compressed.push_back(0xA0);
    compressed.push_back(0x03);

    auto decompressed = gcesfa::compression::DecompressYaz0(compressed);
    std::string result(decompressed.begin(), decompressed.end());
    assert(result == text);
}

} // anonymous namespace

int main() {
    try {
        TestDetection();
        TestDecompressLiterals();
        TestDecompressBackreference();
        std::cout << "test_yaz0: all tests passed successfully!\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "test_yaz0 failed: " << e.what() << "\n";
        return 1;
    }
}
