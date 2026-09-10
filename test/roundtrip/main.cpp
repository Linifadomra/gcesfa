/**
 * @file main.cpp
 *
 * Generic roundtrip test for GCESFA format parsers.
 *
 * Tests the pipeline: BE file → Parse → Export LE → Parse → Export BE
 * and verifies the final BE output matches the original.
 *
 * Usage:
 *   roundtrip_test < input.bmd
 *   roundtrip_test input.blo
 *   cat file.arc | roundtrip_test
 */

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>
#ifdef _WIN32
#include <io.h>
#define isatty _isatty
#define fileno _fileno
#else
#include <unistd.h>
#endif

#include "gcesfa/gcesfa.hpp"
#include "gcesfa/context.hpp"
#include "esfa/interface/registry.hpp"
#include "esfa/processing/binary/reader.hpp"
#include "esfa/processing/binary/writer.hpp"
#include "esfa/processing/stream/memory_stream.hpp"

namespace {

struct DiffRegion {
    size_t offset = 0;
    size_t length = 0;
    std::vector<uint8_t> orig;
    std::vector<uint8_t> fin;
};

struct DiffReport {
    bool matches = true;
    size_t originalSize = 0;
    size_t finalSize = 0;
    size_t firstDiffOffset = 0;
    size_t totalDifferences = 0;
    size_t consecutiveDiffBytes = 0;
    std::vector<DiffRegion> regions;
};

std::string GetExtension(const std::string& filename) {
    auto dot = filename.rfind('.');
    if (dot == std::string::npos || dot + 1 >= filename.size()) {
        return "";
    }
    std::string ext = filename.substr(dot + 1);
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return ext;
}

std::vector<uint8_t> ReadStdin() {
    std::vector<uint8_t> buffer;
    char byte;
    while (std::cin.read(&byte, 1)) {
        buffer.push_back(static_cast<uint8_t>(byte));
    }
    return buffer;
}

std::vector<uint8_t> ReadFile(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        throw std::runtime_error("Failed to open file: " + path.string());
    }

    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::vector<uint8_t> buffer(static_cast<size_t>(size));
    if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
        throw std::runtime_error("Failed to read file: " + path.string());
    }

    return buffer;
}

std::shared_ptr<esfa::interface::ParsedAsset> ParseFormat(
    esfa::interface::Registry& registry,
    const std::string& format,
    const std::vector<uint8_t>& data,
    esfa::bit::Endianness endianness)
{
    auto stream = std::make_shared<esfa::stream::MemoryStream>(data);
    esfa::binary::Reader reader(stream);
    reader.SetEndianness(endianness);

    esfa::interface::AssetMeta meta;
    meta.name = format;
    meta.offset = 0;
    meta.size = static_cast<uint32_t>(data.size());
    meta.sourceFile = format;

    std::any ctx = gcesfa::GcContext{&registry};
    return registry.Parse(format, reader, meta, ctx);
}

std::vector<uint8_t> ExportFormat(
    esfa::interface::Registry& registry,
    const std::string& format,
    std::shared_ptr<esfa::interface::ParsedAsset> asset,
    esfa::bit::Endianness endianness)
{
    auto stream = std::make_shared<esfa::stream::MemoryStream>();
    esfa::binary::Writer writer(stream);
    writer.SetEndianness(endianness);

    std::any ctx = gcesfa::GcContext{&registry};
    registry.Export(format, writer, asset, ctx);
    writer.Close();

    return stream->GetBuffer();
}

DiffReport CompareBinary(const std::vector<uint8_t>& original,
                         const std::vector<uint8_t>& final)
{
    DiffReport report;
    report.originalSize = original.size();
    report.finalSize = final.size();

    if (original == final) {
        report.matches = true;
        return report;
    }

    report.matches = false;

    const size_t kMaxRegions = 128;
    const size_t kMaxShow = 32;

    size_t minSize = std::min(original.size(), final.size());
    bool foundFirst = false;

    size_t i = 0;
    while (i < minSize) {
        if (original[i] == final[i]) {
            ++i;
            continue;
        }
        size_t start = i;
        while (i < minSize && original[i] != final[i]) {
            ++i;
        }
        size_t length = i - start;
        report.totalDifferences += length;
        if (!foundFirst) {
            report.firstDiffOffset = start;
            report.consecutiveDiffBytes = length;
            foundFirst = true;
        }
        if (report.regions.size() < kMaxRegions) {
            DiffRegion region;
            region.offset = start;
            region.length = length;
            size_t shown = std::min(length, kMaxShow);
            region.orig.assign(original.begin() + start,
                               original.begin() + start + shown);
            region.fin.assign(final.begin() + start,
                              final.begin() + start + shown);
            report.regions.push_back(std::move(region));
        }
    }

    // Handle trailing size mismatch as differences
    if (original.size() != final.size()) {
        size_t extraStart = minSize;
        size_t extraLen = std::max(original.size(), final.size()) - minSize;
        report.totalDifferences += extraLen;
        if (!foundFirst) {
            report.firstDiffOffset = extraStart;
            report.consecutiveDiffBytes = extraLen;
            foundFirst = true;
        }
        if (report.regions.size() < kMaxRegions) {
            DiffRegion region;
            region.offset = extraStart;
            region.length = extraLen;
            size_t shown = std::min(extraLen, kMaxShow);
            region.orig.assign(original.begin() + extraStart,
                               original.begin() + extraStart +
                                   std::min(shown, original.size() - extraStart));
            region.fin.assign(final.begin() + extraStart,
                              final.begin() + extraStart +
                                  std::min(shown, final.size() - extraStart));
            report.regions.push_back(std::move(region));
        }
    }

    return report;
}

void PrintHexDump(const std::vector<uint8_t>& data, size_t offset, size_t count) {
    size_t start = (offset > 16) ? offset - 16 : 0;
    size_t end = std::min(offset + count + 16, data.size());

    for (size_t i = start; i < end; i += 16) {
        printf("  %08zx: ", i);

        // Hex bytes
        for (size_t j = 0; j < 16; ++j) {
            if (i + j < end && i + j < data.size()) {
                if (i + j == offset) {
                    printf("\033[1;31m%02x\033[0m ", data[i + j]);
                } else {
                    printf("%02x ", data[i + j]);
                }
            } else {
                printf("   ");
            }
        }

        printf(" |");

        // ASCII representation
        for (size_t j = 0; j < 16 && i + j < end && i + j < data.size(); ++j) {
            uint8_t c = data[i + j];
            if (i + j == offset) {
                printf("\033[1;31m%c\033[0m", (c >= 32 && c < 127) ? c : '.');
            } else {
                printf("%c", (c >= 32 && c < 127) ? c : '.');
            }
        }
        printf("|\n");
    }
}

void PrintDiffReport(const DiffReport& report,
                     const std::vector<uint8_t>& original,
                     const std::vector<uint8_t>& final)
{
    (void)final;
    if (report.matches) {
        std::cout << "\n\033[1;32m✓ PASS\033[0m - Binary roundtrip successful\n";
        std::cout << "  File size: " << report.originalSize << " bytes\n";
        return;
    }

    std::cout << "\n\033[1;31m✗ FAIL\033[0m - Binary mismatch detected\n\n";
    std::cout << "Size:\n";
    std::cout << "  Original: " << report.originalSize << " bytes\n";
    std::cout << "  Final:    " << report.finalSize << " bytes\n";

    if (report.originalSize != report.finalSize) {
        std::cout << "  \033[1;33mΔ Size:   "
                  << static_cast<int64_t>(report.finalSize) - static_cast<int64_t>(report.originalSize)
                  << " bytes\033[0m\n";
    }

    std::cout << "\nDifferences:\n";
    std::cout << "  Total bytes differing: " << report.totalDifferences << " / "
              << std::min(report.originalSize, report.finalSize) << " ("
              << (100.0 * report.totalDifferences / std::max(report.originalSize, report.finalSize))
              << "%)\n";

    std::cout << "  First difference:      0x" << std::hex << report.firstDiffOffset
              << std::dec << " (byte " << report.firstDiffOffset << ")\n";
    std::cout << "  Diff regions:          " << report.regions.size()
              << (report.regions.size() == 128 ? " (truncated)" : "") << "\n";

    for (const auto& region : report.regions) {
        std::cout << "\n  @0x" << std::hex << region.offset << std::dec
                  << "  len=" << region.length << "\n";
        auto printBytes = [](const char* label, const std::vector<uint8_t>& bytes) {
            std::cout << "    " << label << " ";
            char buf[4];
            for (uint8_t b : bytes) {
                std::snprintf(buf, sizeof(buf), "%02x ", b);
                std::cout << buf;
            }
            std::cout << "\n";
        };
        printBytes("orig:", region.orig);
        printBytes("fin :", region.fin);
    }
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        std::vector<uint8_t> inputData;
        std::string filename;
        std::string format;

        // Read input
        if (argc > 1) {
            // File argument provided
            filename = argv[1];
            inputData = ReadFile(filename);
            format = GetExtension(filename);
        } else {
            // Read from stdin
            if (isatty(fileno(stdin))) {
                std::cerr << "Usage: " << (argc > 0 ? argv[0] : "roundtrip_test")
                          << " [input_file]\n";
                std::cerr << "  or pipe input via stdin\n";
                return 1;
            }
            inputData = ReadStdin();

            // Try to detect format from env var or assume from context
            const char* envFormat = std::getenv("ROUNDTRIP_FORMAT");
            if (envFormat) {
                format = envFormat;
            } else {
                std::cerr << "Error: Format detection from stdin requires filename argument "
                          << "or ROUNDTRIP_FORMAT environment variable\n";
                std::cerr << "Example: ROUNDTRIP_FORMAT=bmd " << argv[0] << " < input.bmd\n";
                return 1;
            }
        }

        if (format.empty()) {
            std::cerr << "Error: Could not determine file format\n";
            return 1;
        }

        if (inputData.empty()) {
            std::cerr << "Error: Input file is empty\n";
            return 1;
        }

        // Initialize registry
        auto registry = esfa::interface::Registry{};
        gcesfa::RegisterDefaultFormats(registry);

        if (!registry.ContainsReader(format)) {
            std::cerr << "Error: No parser registered for format '" << format << "'\n";
            return 1;
        }

        if (!registry.ContainsWriter(format)) {
            std::cerr << "Error: No writer registered for format '" << format << "'\n";
            return 1;
        }

        std::cout << "Roundtrip test for format: " << format << "\n";
        std::cout << "Input size: " << inputData.size() << " bytes\n";

        // Step 1: Parse BE → Native
        std::cout << "\n[1/5] Parsing BE → Native..." << std::flush;
        auto asset1 = ParseFormat(registry, format, inputData, esfa::bit::Endianness::Big);
        std::cout << " OK\n";

        // Step 2: Export Native → LE
        std::cout << "[2/5] Exporting Native → LE..." << std::flush;
        auto nativeLE = ExportFormat(registry, format, asset1, esfa::bit::Endianness::Native);
        std::cout << " OK (" << nativeLE.size() << " bytes)\n";

        // Step 2b: Export the BE-parsed asset straight back to BE.
        std::cout << "[2b] Direct BE identity check..." << std::flush;
        auto directBE = ExportFormat(registry, format, asset1, esfa::bit::Endianness::Big);
        auto beReport = CompareBinary(inputData, directBE);
        std::cout << (beReport.matches ? " PASS" : " FAIL") << "\n";
        std::cout << "\n--- Direct BE -> parse -> BE ---\n";
        PrintDiffReport(beReport, inputData, directBE);
        std::cout << "\n--- BE -> LE -> parse -> BE (proxy) ---\n";

        // Step 3: Parse LE → Native
        std::cout << "[3/5] Parsing LE → Native..." << std::flush;
        auto asset2 = ParseFormat(registry, format, nativeLE, esfa::bit::Endianness::Native);
        std::cout << " OK\n";

        // Step 4: Export Native → BE
        std::cout << "[4/5] Exporting Native → BE..." << std::flush;
        auto finalBE = ExportFormat(registry, format, asset2, esfa::bit::Endianness::Big);
        std::cout << " OK (" << finalBE.size() << " bytes)\n";

        // Compare
        std::cout << "\n[5/5] Comparing original vs. final..." << std::flush;
        auto report = CompareBinary(inputData, finalBE);
        std::cout << " Done\n";

        PrintDiffReport(report, inputData, finalBE);

        return report.matches ? 0 : 1;

    } catch (const std::exception& e) {
        std::cerr << "\n\033[1;31mError:\033[0m " << e.what() << "\n";
        return 1;
    }
}
