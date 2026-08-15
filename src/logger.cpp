#include "gcesfa/logger.hpp"

#include <cstdio>
#include <iostream>
#include <utility>
#include <vector>

namespace gcesfa {

namespace {

Logger& GetLogger()
{
    static Logger logger = [](LogLevel level, std::string_view message) {
        const char* prefix = "";

        switch (level) {
        case LogLevel::Debug:   prefix = "[DEBUG] "; break;
        case LogLevel::Info:    prefix = "[INFO] "; break;
        case LogLevel::Warning: prefix = "[WARNING] "; break;
        case LogLevel::Error:   prefix = "[ERROR] "; break;
        }

        std::cout << prefix << message << '\n';
    };

    return logger;
}

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wformat-nonliteral"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
#endif

std::string Format(const char* format, va_list args)
{
    va_list copy;
    va_copy(copy, args);

    const int size = std::vsnprintf(nullptr, 0, format, copy);
    va_end(copy);

    if (size <= 0)
        return {};

    std::string result(static_cast<std::size_t>(size), '\0');
    std::vsnprintf(result.data(), result.size() + 1, format, args);

    return result;
}

#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif


} // namespace

void setLogger(Logger logger)
{
    if (logger) {
        GetLogger() = std::move(logger);
        return;
    }

    GetLogger() = [](LogLevel level, std::string_view message) {
        const char* prefix = "";

        switch (level) {
        case LogLevel::Debug:   prefix = "[DEBUG] "; break;
        case LogLevel::Info:    prefix = "[INFO] "; break;
        case LogLevel::Warning: prefix = "[WARNING] "; break;
        case LogLevel::Error:   prefix = "[ERROR] "; break;
        }

        std::cout << prefix << message << '\n';
    };
}

void log(LogLevel level, const char* format, ...)
{
    va_list args;
    va_start(args, format);

    std::string message = Format(format, args);

    va_end(args);

    GetLogger()(level, message);
}

} // namespace gcesfa
