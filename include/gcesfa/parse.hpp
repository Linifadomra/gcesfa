#pragma once

#include <any>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "esfa/esfa.hpp"
#include "esfa/processing/stream/memory_stream.hpp"
#include "esfa/processing/stream/memory_view_stream.hpp"
#include "gcesfa/context.hpp"
#include "gcesfa/formats/formats.hpp"

namespace gcesfa {

inline const esfa::interface::Registry& DefaultRegistry() {
    static const esfa::interface::Registry registry = [] {
        esfa::interface::Registry reg;
        formats::RegisterAll(reg);
        return reg;
    }();
    return registry;
}

template <typename T>
std::shared_ptr<T> Parse(const std::string& typeKey, const uint8_t* data, size_t size) {
    if (data == nullptr || size == 0) return nullptr;
    const auto& registry = DefaultRegistry();
    for (esfa::bit::Endianness endianness : {esfa::bit::Endianness::Big, esfa::bit::Endianness::Little}) {
        try {
            esfa::Processor processor(registry);
            esfa::interface::AssetMeta meta;
            meta.size = size;
            std::any ctx = gcesfa::GcContext{};
            auto stream = std::make_shared<esfa::stream::MemoryViewStream>(
                reinterpret_cast<const char*>(data), size);
            auto parsed = processor.ParseAsset(typeKey, stream, meta, ctx, endianness);
            if (auto typed = std::dynamic_pointer_cast<T>(parsed)) {
                return typed;
            }
        } catch (...) {
        }
    }
    return nullptr;
}

inline bool Serialize(const std::string& typeKey,
                      const std::shared_ptr<esfa::interface::ParsedAsset>& asset,
                      std::vector<uint8_t>& out,
                      esfa::bit::Endianness endianness = esfa::bit::Endianness::Big) {
    out.clear();
    if (!asset) return false;
    try {
        esfa::Processor processor(DefaultRegistry());
        std::any ctx = gcesfa::GcContext{};
        auto stream = std::make_shared<esfa::stream::MemoryStream>();
        processor.ExportAsset(typeKey, asset, stream, ctx, endianness,
                              std::numeric_limits<uint64_t>::max());
        const auto& buffer = stream->GetBuffer();
        out.assign(reinterpret_cast<const uint8_t*>(buffer.data()),
                   reinterpret_cast<const uint8_t*>(buffer.data()) + buffer.size());
        return !out.empty();
    } catch (...) {
        out.clear();
        return false;
    }
}

} // namespace gcesfa
