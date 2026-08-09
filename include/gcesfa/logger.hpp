#pragma once

#include <cstdarg>
#include <functional>
#include <string_view>

namespace gcesfa {

enum class LogLevel {
    Debug,
    Info,
    Warning,
    Error,
};

using Logger = std::function<void(LogLevel, std::string_view)>;

void setLogger(Logger logger);

void log(LogLevel level, const char* format, ...);

} // namespace gcesfa
