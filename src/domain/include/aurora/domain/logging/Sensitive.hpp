#pragma once

#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace aurora::domain::logging {

/// Wrapper for sensitive values (paths, URLs, credentials, PII).
/// Always formats as "<redacted>" unless explicitly unwrapped via unsafeUnwrap().
template <typename T> class Sensitive {
  public:
    explicit Sensitive(T value) : value_(std::move(value)) {}

    [[nodiscard]] const T& unsafeUnwrap() const noexcept {
        return value_;
    }

    friend std::ostream& operator<<(std::ostream& os, const Sensitive<T>&) {
        return os << "<redacted>";
    }

  private:
    T value_;
};

template <typename T> struct IsSensitive : std::false_type {};

template <typename T> struct IsSensitive<Sensitive<T>> : std::true_type {};

template <typename T> inline constexpr bool kIsSensitive = IsSensitive<std::decay_t<T>>::value;

template <typename T> [[nodiscard]] std::string toLogString(const T& value) {
    using Decayed = std::decay_t<T>;
    if constexpr (kIsSensitive<Decayed>) {
        return "<redacted>";
    } else if constexpr (std::is_same_v<Decayed, bool>) {
        return value ? "true" : "false";
    } else if constexpr (std::is_same_v<Decayed, std::string>) {
        return value;
    } else if constexpr (std::is_same_v<Decayed, std::string_view>) {
        return std::string(value);
    } else if constexpr (std::is_convertible_v<Decayed, std::string_view>) {
        return std::string(std::string_view(value));
    } else {
        std::ostringstream oss;
        oss << value;
        return oss.str();
    }
}

} // namespace aurora::domain::logging
