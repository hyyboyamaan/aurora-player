#include "aurora/app/UpdateMetadataVerifier.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

using namespace aurora::app;

} // namespace

TEST_CASE("Slice 154: Opt-in signed update metadata verification", "[update_metadata]") {
    UpdateCheckPolicy policy;
    REQUIRE_FALSE(policy.isEnabled());

    const std::string pubKey = "aurora-release-pin-2026";
    UpdateMetadataVerifier verifier(pubKey);
    const AppSemVer current{1, 0, 0};
    const std::uint64_t now = 1'735'516'800ULL;

    UpdateMetadata valid;
    valid.version = AppSemVer{1, 1, 0};
    valid.expiresAtUnixSec = now + 86'400ULL;
    valid.downloadUrl = "https://releases.aurora-player.org/v1.1.0/aurora.zip";
    valid.artifactSha256 = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    valid.signatureHex = UpdateMetadataVerifier::computeSignatureHex(valid, pubKey);

    auto okRes = verifier.verifyAndCheckAvailable(valid, current, now);
    REQUIRE(okRes.isOk());
    REQUIRE(okRes.value());

    // Same version -> no update
    UpdateMetadata same = valid;
    same.version = current;
    same.signatureHex = UpdateMetadataVerifier::computeSignatureHex(same, pubKey);
    auto sameRes = verifier.verifyAndCheckAvailable(same, current, now);
    REQUIRE(sameRes.isOk());
    REQUIRE_FALSE(sameRes.value());

    // Tampered metadata rejected
    UpdateMetadata tampered = valid;
    tampered.downloadUrl = "https://evil.example.com/malware.exe";
    REQUIRE(verifier.verifyAndCheckAvailable(tampered, current, now).isErr());

    // Expired metadata (freeze attack) rejected
    REQUIRE(
        verifier.verifyAndCheckAvailable(valid, current, valid.expiresAtUnixSec + 10ULL).isErr());

    // Downgrade (rollback attack) rejected
    UpdateMetadata older = valid;
    older.version = AppSemVer{0, 9, 9};
    older.signatureHex = UpdateMetadataVerifier::computeSignatureHex(older, pubKey);
    REQUIRE(verifier.verifyAndCheckAvailable(older, current, now).isErr());

    // Non-HTTPS URL rejected even if signed
    UpdateMetadata httpUrl = valid;
    httpUrl.downloadUrl = "http://releases.aurora-player.org/v1.1.0/aurora.zip";
    httpUrl.signatureHex = UpdateMetadataVerifier::computeSignatureHex(httpUrl, pubKey);
    REQUIRE(verifier.verifyAndCheckAvailable(httpUrl, current, now).isErr());
}
