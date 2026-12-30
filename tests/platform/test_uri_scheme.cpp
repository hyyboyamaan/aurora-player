#include <aurora/platform/AuroraUriHandler.hpp>
#include <catch2/catch_test_macros.hpp>

using aurora::platform::AuroraUriSettings;
using aurora::platform::canRegisterUriScheme;
using aurora::platform::parseAuroraOpenUri;

TEST_CASE("Slice 173: aurora:// registration is opt-in and forbidden in portable mode",
          "[uri_scheme]") {
    REQUIRE_FALSE(canRegisterUriScheme(AuroraUriSettings{false, false}));
    REQUIRE_FALSE(canRegisterUriScheme(AuroraUriSettings{true, true}));
    REQUIRE(canRegisterUriScheme(AuroraUriSettings{true, false}));

    const auto disabledRes =
        parseAuroraOpenUri("aurora://open?url=https%3A%2F%2Fexample.com%2Fstream.m3u8",
                           AuroraUriSettings{false, false});
    REQUIRE_FALSE(disabledRes.isOk());
}

TEST_CASE("Slice 173: parseAuroraOpenUri validates safe URLs and rejects hostile inputs",
          "[uri_scheme]") {
    const AuroraUriSettings enabled{true, false};

    const auto ok =
        parseAuroraOpenUri("aurora://open?url=https%3A%2F%2Fmedia.example.org%2Fclip.mp4", enabled);
    REQUIRE(ok.isOk());
    REQUIRE(ok.value().targetUrl == "https://media.example.org/clip.mp4");
    REQUIRE(ok.value().displayHost == "media.example.org");
    REQUIRE_FALSE(ok.value().hasIdnOrHomographRisk);

    SECTION("Rejects local paths, file://, userinfo, extra args, and bad encoding") {
        REQUIRE_FALSE(
            parseAuroraOpenUri("aurora://open?url=file%3A%2F%2F%2Fetc%2Fpasswd", enabled).isOk());
        REQUIRE_FALSE(
            parseAuroraOpenUri("aurora://open?url=C%3A%5CWindows%5Cwin.ini", enabled).isOk());
        REQUIRE_FALSE(
            parseAuroraOpenUri("aurora://open?url=https%3A%2F%2Fuser%3Apass%40example.com%2Fa.mp4",
                               enabled)
                .isOk());
        REQUIRE_FALSE(parseAuroraOpenUri(
                          "aurora://open?url=https%3A%2F%2Fexample.com%2Fa.mp4&exec=1", enabled)
                          .isOk());
        REQUIRE_FALSE(
            parseAuroraOpenUri("aurora://play?url=https%3A%2F%2Fexample.com", enabled).isOk());
        REQUIRE_FALSE(parseAuroraOpenUri("aurora://open?url=%ZZ", enabled).isOk());
    }
}
