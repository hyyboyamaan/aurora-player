#pragma once

#include "aurora/domain/logging/ILogger.hpp"

#include <iostream>
#include <mutex>
#include <ostream>
#include <vector>

namespace aurora::domain::logging {

class NullLogger final : public ILogger {
public:
    [[nodiscard]] LogLevel minLevel() const noexcept override {
        return LogLevel::Off;
    }

    void log(
        LogLevel,
        std::string_view,
        std::string_view,
        std::vector<LogField> = {}
    ) override {}
};

class InMemoryLogger final : public ILogger {
public:
    explicit InMemoryLogger(LogLevel minLevel = LogLevel::Trace) noexcept : minLevel_(minLevel) {}

    [[nodiscard]] LogLevel minLevel() const noexcept override {
        return minLevel_;
    }

    void setMinLevel(LogLevel level) noexcept {
        minLevel_ = level;
    }

    void log(
        LogLevel level,
        std::string_view category,
        std::string_view message,
        std::vector<LogField> fields = {}
    ) override;

    [[nodiscard]] std::vector<LogRecord> records() const;
    void clear();

private:
    LogLevel minLevel_;
    mutable std::mutex mutex_;
    std::vector<LogRecord> records_;
};

class ConsoleLogger final : public ILogger {
public:
    explicit ConsoleLogger(
        LogLevel minLevel = LogLevel::Info,
        std::ostream& stream = std::clog
    ) noexcept
        : minLevel_(minLevel), stream_(&stream) {}

    [[nodiscard]] LogLevel minLevel() const noexcept override {
        return minLevel_;
    }

    void log(
        LogLevel level,
        std::string_view category,
        std::string_view message,
        std::vector<LogField> fields = {}
    ) override;

private:
    LogLevel minLevel_;
    std::ostream* stream_;
    mutable std::mutex mutex_;
};

} // namespace aurora::domain::logging
