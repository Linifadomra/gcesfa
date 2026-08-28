#pragma once

#include <any>
#include <stdexcept>

#include "esfa/interface/registry.hpp"
#include "gcesfa.hpp"

namespace gcesfa {

struct GcContext
{
    esfa::interface::Registry* registry = nullptr;
    // GC-specific addressing and parsing context state
};

inline esfa::interface::Registry& GetRegistry(std::any& ctx)
{
    if (!ctx.has_value())
    {
        throw std::runtime_error("gcesfa::GetRegistry: ctx has no value");
    }

    GcContext* gcCtx = nullptr;
    try
    {
        gcCtx = &std::any_cast<GcContext&>(ctx);
    }
    catch (const std::bad_any_cast&)
    {
        throw std::runtime_error("gcesfa::GetRegistry: ctx does not hold a GcContext");
    }

    if (gcCtx->registry == nullptr)
    {
        throw std::runtime_error("gcesfa::GetRegistry: GcContext holds a null Registry*");
    }

    return *gcCtx->registry;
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
