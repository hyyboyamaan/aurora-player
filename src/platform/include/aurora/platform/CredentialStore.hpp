#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace aurora::platform {

/// RAII wrapper for secret strings that zeroes memory on destruction and redacts formatting.
class SensitiveString {
  public:
    SensitiveString() = default;
    explicit SensitiveString(std::string value) : value_(std::move(value)) {}
    ~SensitiveString();

    SensitiveString(const SensitiveString& other) = default;
    SensitiveString& operator=(const SensitiveString& other);
    SensitiveString(SensitiveString&& other) noexcept;
    SensitiveString& operator=(SensitiveString&& other) noexcept;

    [[nodiscard]] std::string_view expose() const noexcept {
        return value_;
    }
    [[nodiscard]] bool empty() const noexcept {
        return value_.empty();
    }
    [[nodiscard]] static constexpr std::string_view redactedPlaceholder() noexcept {
        return "[REDACTED]";
    }

    void clear() noexcept;

    bool operator==(const SensitiveString& other) const noexcept {
        return value_ == other.value_;
    }

  private:
    std::string value_;
};

class ICredentialStore {
  public:
    virtual ~ICredentialStore() = default;

    [[nodiscard]] virtual bool isPersistentBackendAvailable() const noexcept = 0;
    virtual domain::errors::Result<void> put(std::string_view key,
                                             const SensitiveString& secret) = 0;
    [[nodiscard]] virtual domain::errors::Result<std::optional<SensitiveString>>
    get(std::string_view key) const = 0;
    virtual domain::errors::Result<void> remove(std::string_view key) = 0;
};

/// Session-only in-memory fallback when no OS secure credential backend is available.
/// Never writes secrets to disk.
class SessionOnlyCredentialStore final : public ICredentialStore {
  public:
    [[nodiscard]] bool isPersistentBackendAvailable() const noexcept override {
        return false;
    }
    domain::errors::Result<void> put(std::string_view key, const SensitiveString& secret) override;
    [[nodiscard]] domain::errors::Result<std::optional<SensitiveString>>
    get(std::string_view key) const override;
    domain::errors::Result<void> remove(std::string_view key) override;

  private:
    std::map<std::string, SensitiveString, std::less<>> entries_;
};

/// Platform credential store factory (Windows Credential Manager on Win32 when enabled,
/// otherwise SessionOnlyCredentialStore without plaintext persistence).
class PlatformCredentialStore final : public ICredentialStore {
  public:
    explicit PlatformCredentialStore(bool backendAvailable = false);

    [[nodiscard]] bool isPersistentBackendAvailable() const noexcept override {
        return backendAvailable_;
    }
    domain::errors::Result<void> put(std::string_view key, const SensitiveString& secret) override;
    [[nodiscard]] domain::errors::Result<std::optional<SensitiveString>>
    get(std::string_view key) const override;
    domain::errors::Result<void> remove(std::string_view key) override;

  private:
    bool backendAvailable_{false};
    SessionOnlyCredentialStore sessionFallback_;
};

} // namespace aurora::platform
