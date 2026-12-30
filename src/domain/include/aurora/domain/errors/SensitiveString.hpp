#pragma once

#include <string>
#include <string_view>

namespace aurora::domain::errors {

/// RAII wrapper for secret strings that zeroes memory on destruction and redacts formatting.
class SensitiveString {
  public:
    SensitiveString() = default;
    explicit SensitiveString(std::string value) : value_(std::move(value)) {}
    ~SensitiveString() {
        clear();
    }

    SensitiveString(const SensitiveString& other) = default;
    SensitiveString& operator=(const SensitiveString& other) {
        if (this != &other) {
            clear();
            value_ = other.value_;
        }
        return *this;
    }
    SensitiveString(SensitiveString&& other) noexcept : value_(std::move(other.value_)) {
        other.clear();
    }
    SensitiveString& operator=(SensitiveString&& other) noexcept {
        if (this != &other) {
            clear();
            value_ = std::move(other.value_);
            other.clear();
        }
        return *this;
    }

    [[nodiscard]] std::string_view expose() const noexcept {
        return value_;
    }
    [[nodiscard]] bool empty() const noexcept {
        return value_.empty();
    }
    [[nodiscard]] static constexpr std::string_view redactedPlaceholder() noexcept {
        return "[REDACTED]";
    }

    void clear() noexcept {
        if (!value_.empty()) {
            volatile char* p = value_.data();
            for (std::size_t i = 0; i < value_.size(); ++i) {
                p[i] = 0;
            }
        }
        value_.clear();
    }

    bool operator==(const SensitiveString& other) const noexcept {
        return value_ == other.value_;
    }

  private:
    std::string value_;
};

} // namespace aurora::domain::errors
