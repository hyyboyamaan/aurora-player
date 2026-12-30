#pragma once

#include "aurora/domain/logging/ILogger.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <ostream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace aurora::domain::logging {

class NullLogger final : public ILogger {
  public:
    [[nodiscard]] LogLevel minLevel() const noexcept override {
        return LogLevel::Off;
    }

    void log(LogLevel, std::string_view, std::string_view, std::vector<LogField> = {}) override {}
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

    void log(LogLevel level, std::string_view category, std::string_view message,
             std::vector<LogField> fields = {}) override;

    [[nodiscard]] std::vector<LogRecord> records() const;
    void clear();

  private:
    LogLevel minLevel_;
    mutable std::mutex mutex_;
    std::vector<LogRecord> records_;
};

class ConsoleLogger final : public ILogger {
  public:
    explicit ConsoleLogger(LogLevel minLevel = LogLevel::Info,
                           std::ostream& stream = std::clog) noexcept
        : minLevel_(minLevel), stream_(&stream) {}

    [[nodiscard]] LogLevel minLevel() const noexcept override {
        return minLevel_;
    }

    void log(LogLevel level, std::string_view category, std::string_view message,
             std::vector<LogField> fields = {}) override;

  private:
    LogLevel minLevel_;
    std::ostream* stream_;
    mutable std::mutex mutex_;
};

class RotatingJsonFileLogger final : public ILogger {
  public:
    RotatingJsonFileLogger(std::filesystem::path logFilePath,
                           LogLevel defaultLevel = LogLevel::Warn,
                           std::size_t maxFileBytes = 1024U * 1024U, std::size_t maxFiles = 5U);

    [[nodiscard]] LogLevel minLevel() const noexcept override {
        return defaultLevel_;
    }

    void setDefaultLevel(LogLevel level) noexcept;
    void setCategoryLevel(std::string category, LogLevel level);
    [[nodiscard]] LogLevel effectiveLevel(std::string_view category) const;

    void setIncludePathsForDiagnosticExport(bool includePaths) noexcept {
        includePaths_ = includePaths;
    }
    [[nodiscard]] bool includePaths() const noexcept {
        return includePaths_;
    }

    void log(LogLevel level, std::string_view category, std::string_view message,
             std::vector<LogField> fields = {}) override;

    [[nodiscard]] std::string formatJsonLine(LogLevel level, std::string_view category,
                                             std::string_view message,
                                             const std::vector<LogField>& fields) const;

  private:
    void rotateIfNeeded(std::size_t nextBytes);

    std::filesystem::path logFilePath_;
    LogLevel defaultLevel_;
    std::size_t maxFileBytes_;
    std::size_t maxFiles_;
    bool includePaths_{false};
    std::unordered_map<std::string, LogLevel> categoryLevels_;
    mutable std::mutex mutex_;
    std::uint64_t sequence_{0};
};

struct DiagnosticBundlePreview final {
    std::string warningBanner;
    std::vector<std::string> redactedLogs;
    std::vector<std::pair<std::string, std::string>> safeSettings;
    std::string systemSummary;
};

class DiagnosticExportBuilder final {
  public:
    static DiagnosticBundlePreview
    buildPreview(const std::vector<LogRecord>& records,
                 const std::vector<std::pair<std::string, std::string>>& settings,
                 std::string_view engineVersion, bool includePathsWithWarning = false);
};

void routeMpvLogLine(ILogger& logger, LogLevel level, std::string_view rawLine);

} // namespace aurora::domain::logging
