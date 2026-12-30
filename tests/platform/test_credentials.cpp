#include "aurora/platform/CredentialStore.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace aurora::platform;

TEST_CASE("Slice 109: SensitiveString redaction and SessionOnlyCredentialStore roundtrip",
          "[platform][credentials]") {
    SensitiveString secret("super-secret-api-key");
    REQUIRE(SensitiveString::redactedPlaceholder() == "[REDACTED]");
    REQUIRE(secret.expose() == "super-secret-api-key");

    // Unavailable backend falls back to session-only memory (never plaintext disk).
    PlatformCredentialStore store(false);
    REQUIRE_FALSE(store.isPersistentBackendAvailable());

    REQUIRE(store.put("opensubtitles_key", secret).isOk());
    auto loaded = store.get("opensubtitles_key");
    REQUIRE(loaded.isOk());
    REQUIRE(loaded.value().has_value());
    REQUIRE(loaded.value()->expose() == "super-secret-api-key");

    REQUIRE(store.remove("opensubtitles_key").isOk());
    auto afterDel = store.get("opensubtitles_key");
    REQUIRE(afterDel.isOk());
    REQUIRE_FALSE(afterDel.value().has_value());

    secret.clear();
    REQUIRE(secret.empty());
}

#ifdef _WIN32
TEST_CASE("Slice 109: Windows Credential Manager roundtrip", "[platform][credentials]") {
    PlatformCredentialStore winStore(true);
    REQUIRE(winStore.isPersistentBackendAvailable());
    const std::string key = "aurora_test_key_slice109";
    REQUIRE(winStore.put(key, SensitiveString("win-cred-secret")).isOk());
    auto got = winStore.get(key);
    REQUIRE(got.isOk());
    REQUIRE(got.value().has_value());
    REQUIRE(got.value()->expose() == "win-cred-secret");
    REQUIRE(winStore.remove(key).isOk());
    auto gone = winStore.get(key);
    REQUIRE(gone.isOk());
    REQUIRE_FALSE(gone.value().has_value());
}
#endif
