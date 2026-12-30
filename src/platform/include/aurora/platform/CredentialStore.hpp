#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/errors/SensitiveString.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace aurora::platform {

using SensitiveString = aurora::domain::errors::SensitiveString;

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
