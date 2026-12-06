#pragma once

#include "aurora/domain/logging/Sensitive.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace aurora::domain::logging {

enum class LogLevel : std::uint8_t {
    Trace = 0,
    Debug = 1,
    Info = 2,
    Warn = 3,
    Error = 4,
    Off = 5,
};

[[nodiscard]] constexpr std::string_view toString(LogLevel level) noexcept {
    switch (level) {
    case LogLevel::Trace:
        return "TRACE";
    case LogLevel::Debug:
        return "DEBUG";
    case LogLevel::Info:
        return "INFO";
    case LogLevel::Warn:
        return "WARN";
    case LogLevel::Error:
        return "ERROR";
    case LogLevel::Off:
        return "OFF";
    }
    return "OFF";
}

struct LogField {
    std::string key;
    std::string value;
};

template <typename T> [[nodiscard]] LogField makeField(std::string key, const T& value) {
    return LogField{
        .key = std::move(key),
        .value = toLogString(value),
    };
}

struct LogRecord {
    LogLevel level{LogLevel::Info};
    std::string category;
    std::string message;
    std::vector<LogField> fields;
};

class ILogger {
  public:
    virtual ~ILogger() = default;

    [[nodiscard]] virtual LogLevel minLevel() const noexcept = 0;

    [[nodiscard]] bool isEnabled(LogLevel level) const noexcept {
        const auto min = minLevel();
        return min != LogLevel::Off && level != LogLevel::Off &&
               static_cast<std::uint8_t>(level) >= static_cast<std::uint8_t>(min);
    }

    virtual void log(LogLevel level, std::string_view category, std::string_view message,
                     std::vector<LogField> fields = {}) = 0;
};

} // namespace aurora::domain::logging

#define AURORA_LOG_AT(logger, level, category, message, ...)                                       \
    do {                                                                                           \
        if ((logger).isEnabled(level)) {                                                           \
            (logger).log((level), (category), (message), {__VA_ARGS__});                           \
        }                                                                                          \
    } while (false)

#define AURORA_LOG_TRACE(logger, category, message, ...)                                           \
    AURORA_LOG_AT((logger), ::aurora::domain::logging::LogLevel::Trace, (category), (message),     \
                  __VA_ARGS__)

#define AURORA_LOG_DEBUG(logger, category, message, ...)                                           \
    AURORA_LOG_AT((logger), ::aurora::domain::logging::LogLevel::Debug, (category), (message),     \
                  __VA_ARGS__)

#define AURORA_LOG_INFO(logger, category, message, ...)                                            \
    AURORA_LOG_AT((logger), ::aurora::domain::logging::LogLevel::Info, (category), (message),      \
                  __VA_ARGS__)

#define AURORA_LOG_WARN(logger, category, message, ...)                                            \
    AURORA_LOG_AT((logger), ::aurora::domain::logging::LogLevel::Warn, (category), (message),      \
                  __VA_ARGS__)

#define AURORA_LOG_ERROR(logger, category, message, ...)                                           \
    AURORA_LOG_AT((logger), ::aurora::domain::logging::LogLevel::Error, (category), (message),     \
                  __VA_ARGS__)
