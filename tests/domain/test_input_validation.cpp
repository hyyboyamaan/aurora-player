#include "aurora/domain/security/InputValidators.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

using namespace aurora::domain::security;

} // namespace

TEST_CASE("Slice 131: Centralized input validators reject exploit patterns", "[input_validation]") {
    SECTION("path validator rejects traversal, reserved names, control bytes, UNC, and symlinks") {
        REQUIRE(validateSafePath("media/clip.mkv").isOk());
        REQUIRE(validateSafePath(R"(C:\Media\clip.mkv)").isOk());

        REQUIRE(validateSafePath("../etc/passwd").isErr());
        REQUIRE(validateSafePath(R"(media\..\..\secret.txt)").isErr());
        REQUIRE(validateSafePath("CON.txt").isErr());
        REQUIRE(validateSafePath("folder/LPT1").isErr());
        REQUIRE(validateSafePath(std::string_view("bad\0path", 8)).isErr());
        REQUIRE(validateSafePath(R"(\\evil\share\file.mkv)").isErr());
        REQUIRE(validateSafePath("link.mkv", PathValidationOptions{}, true).isErr());
    }

    SECTION("URL validator enforces schemes, blocks userinfo/SSRF, and flags IDN/homographs") {
        REQUIRE(validateSafeUrl("https://cdn.example.com/video.mp4").isOk());
        REQUIRE(validateSafeUrl("javascript:alert(1)").isErr());
        REQUIRE(validateSafeUrl("file:///etc/passwd").isErr());
        REQUIRE(validateSafeUrl("https://user:pass@example.com/video.mp4").isErr());
        REQUIRE(validateSafeUrl("https://example.com:99999/video.mp4").isErr());

        UrlValidationOptions remoteOnly;
        remoteOnly.allowPrivateHosts = false;
        REQUIRE(validateSafeUrl("https://127.0.0.1/admin", remoteOnly).isErr());
        REQUIRE(validateSafeUrl("https://169.254.169.254/latest/meta-data", remoteOnly).isErr());

        const auto idn = inspectUrlDisplaySafety("https://xn--pple-43d.com/login");
        REQUIRE(idn.displayHost == "xn--pple-43d.com");
        REQUIRE(idn.hasIdnOrHomographRisk);

        const auto clean = inspectUrlDisplaySafety("https://example.org/stream");
        REQUIRE(clean.displayHost == "example.org");
        REQUIRE_FALSE(clean.hasIdnOrHomographRisk);
    }

    SECTION("archive validator blocks zip-slip, symlinks, and zip bombs") {
        REQUIRE(validateArchiveEntry("assets/icon.png", 1024, 512, false).isOk());
        REQUIRE(validateArchiveEntry("../../evil.sh", 100, 50, false).isErr());
        REQUIRE(validateArchiveEntry("/abs/path", 100, 50, false).isErr());
        REQUIRE(validateArchiveEntry("bin/symlink", 100, 50, true).isErr());
        REQUIRE(validateArchiveEntry("bomb.bin", 1000000, 10, false).isErr());
    }
}
