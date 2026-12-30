#include "aurora/domain/logging/LogSinks.hpp"

#include "aurora/domain/errors/Redaction.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <utility>

namespace aurora::domain::logging {

namespace {

std::string escapeJson(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char rawCh : s) {
        const auto ch = static_cast<unsigned char>(rawCh);
        switch (ch) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\b':
            out += "\\b";
            break;
        case '\f':
            out += "\\f";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (ch < 0x20U) {
                out += ' ';
            } else {
                out.push_back(static_cast<char>(ch));
            }
            break;
        }
    }
    return out;
}

bool isSecretKey(std::string_view key) {
    std::string lower;
    lower.reserve(key.size());
    for (char ch : key) {
        lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    return lower.find("password") != std::string::npos ||
           lower.find("token") != std::string::npos || lower.find("secret") != std::string::npos ||
           lower.find("api_key") != std::string::npos ||
           lower.find("apikey") != std::string::npos ||
           lower.find("credential") != std::string::npos;
}

} // namespace

void InMemoryLogger::log(LogLevel level, std::string_view category, std::string_view message,
                         std::vector<LogField> fields) {
    if (!isEnabled(level)) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    records_.push_back(LogRecord{
        .level = level,
        .category = std::string(category),
        .message = errors::redactSensitiveText(message),
        .fields =
            [&]() {
                std::vector<LogField> safeFields;
                safeFields.reserve(fields.size());
                for (auto& f : fields) {
                    safeFields.push_back(LogField{
                        std::move(f.key),
                        errors::redactSensitiveText(f.value),
                    });
                }
                return safeFields;
            }(),
    });
}

std::vector<LogRecord> InMemoryLogger::records() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return records_;
}

void InMemoryLogger::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    records_.clear();
}

void ConsoleLogger::log(LogLevel level, std::string_view category, std::string_view message,
                        std::vector<LogField> fields) {
    if (!isEnabled(level) || stream_ == nullptr) {
        return;
    }

    std::ostringstream oss;
    oss << "[" << toString(level) << "] [" << category << "] "
        << errors::redactSensitiveText(message);
    for (const auto& field : fields) {
        oss << " " << field.key << "=" << errors::redactSensitiveText(field.value);
    }
    oss << "\n";

    std::lock_guard<std::mutex> lock(mutex_);
    (*stream_) << oss.str();
}

RotatingJsonFileLogger::RotatingJsonFileLogger(std::filesystem::path logFilePath,
                                               LogLevel defaultLevel, std::size_t maxFileBytes,
                                               std::size_t maxFiles)
    : logFilePath_(std::move(logFilePath)), defaultLevel_(defaultLevel),
      maxFileBytes_(std::max<std::size_t>(maxFileBytes, 256U)),
      maxFiles_(std::max<std::size_t>(maxFiles, 1U)) {}

void RotatingJsonFileLogger::setDefaultLevel(LogLevel level) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    defaultLevel_ = level;
}

void RotatingJsonFileLogger::setCategoryLevel(std::string category, LogLevel level) {
    std::lock_guard<std::mutex> lock(mutex_);
    categoryLevels_.insert_or_assign(std::move(category), level);
}

LogLevel RotatingJsonFileLogger::effectiveLevel(std::string_view category) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = categoryLevels_.find(std::string(category));
    return it != categoryLevels_.end() ? it->second : defaultLevel_;
}

std::string RotatingJsonFileLogger::formatJsonLine(LogLevel level, std::string_view category,
                                                   std::string_view message,
                                                   const std::vector<LogField>& fields) const {
    const std::string safeMsg =
        includePaths_ ? std::string(message) : errors::redactSensitiveText(message);
    std::ostringstream oss;
    oss << "{\"seq\":" << (sequence_ + 1ULL) << ",\"level\":\"" << toString(level)
        << "\",\"category\":\"" << escapeJson(category) << "\",\"message\":\""
        << escapeJson(safeMsg) << "\",\"fields\":{";
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i > 0) {
            oss << ",";
        }
        const std::string val =
            includePaths_ ? fields[i].value : errors::redactSensitiveText(fields[i].value);
        oss << "\"" << escapeJson(fields[i].key) << "\":\"" << escapeJson(val) << "\"";
    }
    oss << "}}\n";
    return oss.str();
}

void RotatingJsonFileLogger::rotateIfNeeded(std::size_t nextBytes) {
    std::error_code ec;
    if (!std::filesystem::exists(logFilePath_, ec)) {
        return;
    }
    const auto currentSize = std::filesystem::file_size(logFilePath_, ec);
    if (ec || currentSize + nextBytes <= maxFileBytes_) {
        return;
    }

    for (std::size_t idx = maxFiles_; idx >= 1; --idx) {
        const auto dst = std::filesystem::path(logFilePath_.string() + "." + std::to_string(idx));
        const auto src =
            (idx == 1)
                ? logFilePath_
                : std::filesystem::path(logFilePath_.string() + "." + std::to_string(idx - 1));
        if (idx == maxFiles_) {
            std::filesystem::remove(dst, ec);
        }
        if (std::filesystem::exists(src, ec)) {
            std::filesystem::rename(src, dst, ec);
        }
    }
}

void RotatingJsonFileLogger::log(LogLevel level, std::string_view category,
                                 std::string_view message, std::vector<LogField> fields) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = categoryLevels_.find(std::string(category));
    const LogLevel minCatLevel = (it != categoryLevels_.end()) ? it->second : defaultLevel_;
    if (static_cast<int>(level) < static_cast<int>(minCatLevel) || minCatLevel == LogLevel::Off) {
        return;
    }

    const std::string line = formatJsonLine(level, category, message, fields);
    ++sequence_;

    std::error_code ec;
    if (logFilePath_.has_parent_path()) {
        std::filesystem::create_directories(logFilePath_.parent_path(), ec);
    }
    rotateIfNeeded(line.size());

    std::ofstream ofs(logFilePath_, std::ios::app | std::ios::binary);
    if (ofs.is_open()) {
        ofs.write(line.data(), static_cast<std::streamsize>(line.size()));
    }
}

DiagnosticBundlePreview DiagnosticExportBuilder::buildPreview(
    const std::vector<LogRecord>& records,
    const std::vector<std::pair<std::string, std::string>>& settings,
    std::string_view engineVersion, bool includePathsWithWarning) {
    DiagnosticBundlePreview out;
    out.warningBanner =
        includePathsWithWarning
            ? "WARNING: Path redaction disabled for this export; inspect before sharing."
            : "Paths, URLs, and credentials are redacted in this diagnostic bundle.";
    out.systemSummary = "engine=" + errors::redactSensitiveText(engineVersion);

    for (const auto& rec : records) {
        const std::string msg =
            includePathsWithWarning ? rec.message : errors::redactSensitiveText(rec.message);
        out.redactedLogs.push_back(std::string(toString(rec.level)) + " [" + rec.category + "] " +
                                   msg);
    }

    for (const auto& [k, v] : settings) {
        if (isSecretKey(k)) {
            out.safeSettings.emplace_back(k, "<redacted>");
        } else {
            out.safeSettings.emplace_back(
                k, includePathsWithWarning ? v : errors::redactSensitiveText(v));
        }
    }

    return out;
}

void routeMpvLogLine(ILogger& logger, LogLevel level, std::string_view rawLine) {
    logger.log(level, "mpv.engine", errors::redactSensitiveText(rawLine), {});
}

} // namespace aurora::domain::logging
