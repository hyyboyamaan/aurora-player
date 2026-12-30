#include "aurora/platform/CredentialStore.hpp"

#include "aurora/domain/errors/Error.hpp"

// clang-format off
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <wincred.h>
#endif
// clang-format on

#include <cstring>

namespace aurora::platform {

using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::makeError;
using aurora::domain::errors::Result;

namespace {

void secureZero(std::string& s) noexcept {
    if (!s.empty()) {
        volatile char* p = s.data();
        for (std::size_t i = 0; i < s.size(); ++i) {
            p[i] = 0;
        }
    }
    s.clear();
}

#ifdef _WIN32
std::wstring utf8ToWide(std::string_view utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int needed =
        MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) {
        return {};
    }
    std::wstring out(static_cast<std::size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), needed);
    return out;
}
#endif

} // namespace

SensitiveString::~SensitiveString() {
    clear();
}

SensitiveString& SensitiveString::operator=(const SensitiveString& other) {
    if (this != &other) {
        clear();
        value_ = other.value_;
    }
    return *this;
}

SensitiveString::SensitiveString(SensitiveString&& other) noexcept
    : value_(std::move(other.value_)) {
    other.clear();
}

SensitiveString& SensitiveString::operator=(SensitiveString&& other) noexcept {
    if (this != &other) {
        clear();
        value_ = std::move(other.value_);
        other.clear();
    }
    return *this;
}

void SensitiveString::clear() noexcept {
    secureZero(value_);
}

Result<void> SessionOnlyCredentialStore::put(std::string_view key, const SensitiveString& secret) {
    if (key.empty()) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.credentials.empty_key",
                                           "Credential key cannot be empty", false));
    }
    entries_.insert_or_assign(std::string(key), secret);
    return Result<void>::ok();
}

Result<std::optional<SensitiveString>> SessionOnlyCredentialStore::get(std::string_view key) const {
    const auto it = entries_.find(key);
    if (it == entries_.end()) {
        return Result<std::optional<SensitiveString>>::ok(std::nullopt);
    }
    return Result<std::optional<SensitiveString>>::ok(it->second);
}

Result<void> SessionOnlyCredentialStore::remove(std::string_view key) {
    if (const auto it = entries_.find(key); it != entries_.end()) {
        it->second.clear();
        entries_.erase(it);
    }
    return Result<void>::ok();
}

PlatformCredentialStore::PlatformCredentialStore(bool backendAvailable)
    : backendAvailable_(backendAvailable) {}

Result<void> PlatformCredentialStore::put(std::string_view key, const SensitiveString& secret) {
    if (key.empty()) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.credentials.empty_key",
                                           "Credential key cannot be empty", false));
    }
    if (!backendAvailable_) {
        return sessionFallback_.put(key, secret);
    }
#ifdef _WIN32
    const std::wstring target = utf8ToWide("AuroraPlayer:" + std::string(key));
    CREDENTIALW cred{};
    cred.Type = CRED_TYPE_GENERIC;
    cred.TargetName = const_cast<LPWSTR>(target.c_str());
    cred.CredentialBlobSize = static_cast<DWORD>(secret.expose().size());
    cred.CredentialBlob = reinterpret_cast<LPBYTE>(const_cast<char*>(secret.expose().data()));
    cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
    if (!CredWriteW(&cred, 0)) {
        return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                           "error.credentials.write_failed",
                                           "Windows Credential Manager write failed", false));
    }
    return Result<void>::ok();
#else
    return Result<void>::err(makeError(ErrorCode::PlatformUnavailable,
                                       "error.credentials.unavailable",
                                       "Persistent credential backend unavailable", false));
#endif
}

Result<std::optional<SensitiveString>> PlatformCredentialStore::get(std::string_view key) const {
    if (!backendAvailable_) {
        return sessionFallback_.get(key);
    }
#ifdef _WIN32
    const std::wstring target = utf8ToWide("AuroraPlayer:" + std::string(key));
    PCREDENTIALW pcred = nullptr;
    if (!CredReadW(target.c_str(), CRED_TYPE_GENERIC, 0, &pcred)) {
        if (GetLastError() == ERROR_NOT_FOUND) {
            return Result<std::optional<SensitiveString>>::ok(std::nullopt);
        }
        return Result<std::optional<SensitiveString>>::err(
            makeError(ErrorCode::PlatformPermissionDenied, "error.credentials.read_failed",
                      "Windows Credential Manager read failed", false));
    }
    std::string raw(reinterpret_cast<const char*>(pcred->CredentialBlob),
                    pcred->CredentialBlobSize);
    CredFree(pcred);
    SensitiveString out(std::move(raw));
    return Result<std::optional<SensitiveString>>::ok(std::move(out));
#else
    return Result<std::optional<SensitiveString>>::err(
        makeError(ErrorCode::PlatformUnavailable, "error.credentials.unavailable",
                  "Persistent credential backend unavailable", false));
#endif
}

Result<void> PlatformCredentialStore::remove(std::string_view key) {
    if (!backendAvailable_) {
        return sessionFallback_.remove(key);
    }
#ifdef _WIN32
    const std::wstring target = utf8ToWide("AuroraPlayer:" + std::string(key));
    if (!CredDeleteW(target.c_str(), CRED_TYPE_GENERIC, 0) && GetLastError() != ERROR_NOT_FOUND) {
        return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                           "error.credentials.delete_failed",
                                           "Windows Credential Manager delete failed", false));
    }
    return Result<void>::ok();
#else
    return Result<void>::ok();
#endif
}

} // namespace aurora::platform
