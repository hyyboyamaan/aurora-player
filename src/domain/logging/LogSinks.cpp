#include "aurora/domain/logging/LogSinks.hpp"

#include <sstream>
#include <utility>

namespace aurora::domain::logging {

void InMemoryLogger::log(LogLevel level, std::string_view category, std::string_view message,
                         std::vector<LogField> fields) {
    if (!isEnabled(level)) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    records_.push_back(LogRecord{
        .level = level,
        .category = std::string(category),
        .message = std::string(message),
        .fields = std::move(fields),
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
    oss << "[" << toString(level) << "] [" << category << "] " << message;
    for (const auto& field : fields) {
        oss << " " << field.key << "=" << field.value;
    }
    oss << "\n";

    std::lock_guard<std::mutex> lock(mutex_);
    (*stream_) << oss.str();
}

} // namespace aurora::domain::logging
