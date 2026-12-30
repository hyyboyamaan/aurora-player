#include "aurora/plugins/PluginManifest.hpp"

#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

namespace {

using namespace aurora::plugins;

std::string
validManifestJson(std::string_view contentHash,
                  std::string_view caps = R"(["playback.read_state","ui.now_playing_badge"])",
                  std::string_view version = "1.2.0", std::string_view entry = "bin/plugin.wasm") {
    return std::string(R"({
  "id": "org.aurora.now_playing",
  "name": "Now Playing Badge",
  "version": ")") +
           std::string(version) + R"(",
  "author": "Aurora Contributors",
  "apiVersion": 1,
  "minAppVersion": "0.1.0",
  "requestedCapabilities": )" +
           std::string(caps) + R"(,
  "entryPoint": ")" +
           std::string(entry) + R"(",
  "contentSha256": ")" +
           std::string(contentHash) + R"("
})";
}

} // namespace

TEST_CASE("Slice 119: Plugin manifest parsing and validation", "[plugin_manifest]") {
    const std::string payload = "aurora-sample-plugin-bytes";
    const std::string hash = sha256Hex(payload);
    const SemVer appVer{0, 2, 0};

    auto parsed = parsePluginManifest(validManifestJson(hash));
    REQUIRE(parsed.isOk());
    const auto manifest = parsed.value();
    REQUIRE(validatePluginManifest(manifest, appVer).isOk());
    REQUIRE(verifyContentHash(manifest, payload).isOk());

    SECTION("malformed JSON and missing fields are rejected") {
        REQUIRE(parsePluginManifest("").isErr());
        REQUIRE(parsePluginManifest("{not-json").isErr());
        REQUIRE(parsePluginManifest(R"({"id":"org.aurora.test"})").isErr());
        REQUIRE(parsePluginManifest(validManifestJson(hash), 16).isErr());
    }

    SECTION("invalid semver and incompatible apiVersion or minAppVersion are rejected") {
        REQUIRE(parsePluginManifest(validManifestJson(hash, "[]", "01.0.0")).isErr());
        REQUIRE(parsePluginManifest(validManifestJson(hash, "[]", "1.2")).isErr());

        auto badApi = manifest;
        badApi.apiVersion = 99;
        REQUIRE(validatePluginManifest(badApi, appVer).isErr());

        auto newerApp = manifest;
        newerApp.minAppVersion = SemVer{9, 0, 0};
        REQUIRE(validatePluginManifest(newerApp, appVer).isErr());
    }

    SECTION("unknown and duplicate capabilities are rejected") {
        auto unknownCap =
            parsePluginManifest(validManifestJson(hash, R"(["system.execute_shell"])"));
        REQUIRE(unknownCap.isOk());
        REQUIRE(validatePluginManifest(unknownCap.value(), appVer).isErr());

        auto dupCap = parsePluginManifest(
            validManifestJson(hash, R"(["playback.read_state","playback.read_state"])"));
        REQUIRE(dupCap.isOk());
        REQUIRE(validatePluginManifest(dupCap.value(), appVer).isErr());
    }

    SECTION("tampered content and signature checks fail closed") {
        REQUIRE(verifyContentHash(manifest, "tampered-bytes").isErr());

        TrustedPublisherStore store;
        store.addPublisher("aurora-official", "pub-key-hex-1234");
        CanonicalPluginSignatureVerifier verifier;

        const std::string validSigHex =
            CanonicalPluginSignatureVerifier::computeSignatureHex(manifest, "pub-key-hex-1234");
        PluginSignature sig{"aurora-official", "aurora-sha256-keyed-v1", validSigHex};
        REQUIRE(verifier.verify(manifest, sig, store).isOk());

        PluginSignature badSig = sig;
        badSig.signatureHex[0] = (badSig.signatureHex[0] == 'a') ? 'b' : 'a';
        REQUIRE(verifier.verify(manifest, badSig, store).isErr());

        PluginSignature unknownPub = sig;
        unknownPub.publisherId = "untrusted-actor";
        REQUIRE(verifier.verify(manifest, unknownPub, store).isErr());

        store.revokePublisher("aurora-official");
        REQUIRE(verifier.verify(manifest, sig, store).isErr());
    }

    SECTION("duplicate plugin IDs and version downgrades are rejected") {
        std::vector<PluginManifest> installed{manifest};
        REQUIRE(checkDuplicatePluginId(installed, manifest).isErr());

        auto older = manifest;
        older.version = SemVer{1, 1, 9};
        REQUIRE(checkUpgradeAllowed(manifest, older).isErr());

        auto newer = manifest;
        newer.version = SemVer{1, 3, 0};
        REQUIRE(checkUpgradeAllowed(manifest, newer).isOk());
    }

    SECTION("zip-slip, symlinks, and zip-bomb archive entries are rejected") {
        REQUIRE(validatePackageEntries(
                    {{"manifest.json", 512, 256, false}, {"bin/plugin.wasm", 4096, 2048, false}})
                    .isOk());

        REQUIRE(validatePackageEntries({{"../../etc/passwd", 10, 10, false}}).isErr());
        REQUIRE(validatePackageEntries({{"/abs/path", 10, 10, false}}).isErr());
        REQUIRE(validatePackageEntries({{"C:\\win\\path", 10, 10, false}}).isErr());
        REQUIRE(validatePackageEntries({{"bin/link", 10, 10, true}}).isErr());
        REQUIRE(validatePackageEntries({{"bin/bomb.bin", 1000000, 10, false}}).isErr());

        std::vector<PackageEntry> tooMany;
        for (std::size_t i = 0; i < kMaxPackageFiles + 1; ++i) {
            tooMany.push_back({"files/f" + std::to_string(i), 10, 10, false});
        }
        REQUIRE(validatePackageEntries(tooMany).isErr());
    }
}
