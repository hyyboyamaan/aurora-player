#include "aurora/catalog/NetworkLocations.hpp"
#include "aurora/platform/CredentialStore.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace aurora::catalog;
using namespace aurora::platform;

TEST_CASE("Slice 113: NetworkLocationsManager opt-in, TLS/TOFU, credentials, and traversal guards",
          "[catalog][net_locations]") {
    NetworkLocationsManager mgr;
    REQUIRE_FALSE(mgr.networkLocationsEnabled());
    REQUIRE_FALSE(mgr.scanNetworkLocationsEnabled());

    SessionOnlyCredentialStore creds;
    auto storeFn = [&](std::string_view k, const SensitiveString& s) { return creds.put(k, s); };

    NetworkLocation nas{"nas1",     NetworkLocationKind::WebDavHttps, "https://nas.local/media",
                        "Home NAS", std::string("sha256:AABBCC"),     false};

    // Disabled by default -> rejected.
    REQUIRE(mgr.addLocation(nas, SensitiveString("pw123"), storeFn).isErr());

    mgr.setNetworkLocationsEnabled(true);

    // Embedded credentials rejected.
    NetworkLocation badCreds = nas;
    badCreds.baseUrlOrPath = "https://user:pw@nas.local/media";
    REQUIRE(mgr.addLocation(badCreds, std::nullopt, storeFn).isErr());

    // Non-HTTPS WebDAV rejected.
    NetworkLocation plainHttp = nas;
    plainHttp.baseUrlOrPath = "http://nas.local/media";
    REQUIRE(mgr.addLocation(plainHttp, std::nullopt, storeFn).isErr());

    // Valid add stores secret in ICredentialStore, not URL.
    REQUIRE(mgr.addLocation(nas, SensitiveString("pw123"), storeFn).isOk());
    auto stored = creds.get("netloc:nas1");
    REQUIRE(stored.isOk());
    REQUIRE(stored.value().has_value());
    REQUIRE(stored.value()->expose() == "pw123");

    // TOFU verification.
    REQUIRE(mgr.verifyTofuCertificate("nas1", "sha256:AABBCC").isOk());
    REQUIRE(mgr.verifyTofuCertificate("nas1", "sha256:EVIL").isErr());

    // Symlink & traversal entries dropped; huge listings rejected.
    std::vector<NetworkDirectoryEntry> raw{
        {"ok.mkv", "movies/ok.mkv", false, false, 1024},
        {"escape", "../../etc/passwd", false, false, 10},
        {"sym", "movies/link", false, true, 0},
    };
    auto clean = mgr.validateDirectoryListing(raw);
    REQUIRE(clean.isOk());
    REQUIRE(clean.value().size() == 1);
    REQUIRE(clean.value()[0].name == "ok.mkv");

    std::vector<NetworkDirectoryEntry> huge(NetworkLocationsManager::kMaxDirectoryEntries + 1);
    REQUIRE(mgr.validateDirectoryListing(huge).isErr());
}
