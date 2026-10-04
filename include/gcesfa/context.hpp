#pragma once

#include <any>
#include <memory_resource>
#include <stdexcept>

#include "esfa/interface/registry.hpp"
#include "gcesfa.hpp"

namespace gcesfa {

struct GcContext
{
    esfa::interface::Registry* registry = nullptr;
    std::pmr::memory_resource* memoryResource = nullptr;
    // GC-specific addressing and parsing context state
};

inline esfa::interface::Registry& GetRegistry(std::any& ctx)
{
    if (!ctx.has_value())
    {
        throw std::runtime_error("gcesfa::GetRegistry: ctx has no value");
    }

    if (ctx.type() == typeid(GcContext))
    {
        auto& gcCtx = std::any_cast<GcContext&>(ctx);
        if (gcCtx.registry == nullptr)
        {
            throw std::runtime_error("gcesfa::GetRegistry: GcContext holds a null Registry*");
        }
        return *gcCtx.registry;
    }

    if (ctx.type() == typeid(esfa::interface::Registry*))
    {
        auto* reg = std::any_cast<esfa::interface::Registry*>(ctx);
        if (reg == nullptr)
        {
            throw std::runtime_error("gcesfa::GetRegistry: Registry* is null");
        }
        return *reg;
    }

    throw std::runtime_error("gcesfa::GetRegistry: ctx does not hold a typed GcContext");
}

struct GcSession
{
    esfa::interface::Registry registry;
    std::any ctx;

    GcSession()
    {
        RegisterDefaultFormats(registry);
        ctx = GcContext{ &registry };
    }
};

}
