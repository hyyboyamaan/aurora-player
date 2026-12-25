#include "aurora/app/CliParser.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <string>
#include <vector>

using aurora::app::CliAction;
using aurora::app::CliParser;
using aurora::app::CliTargetKind;

TEST_CASE("Slice 079: help and version actions", "[app][cli]") {
    const auto helpRes = CliParser::parse({"aurora_desktop", "--help"});
    REQUIRE(helpRes.ok);
    REQUIRE(helpRes.action == CliAction::ShowHelp);
    REQUIRE(helpRes.output.find("--enqueue") != std::string::npos);

    const auto verRes = CliParser::parse({"aurora_desktop", "-v"});
    REQUIRE(verRes.ok);
    REQUIRE(verRes.action == CliAction::ShowVersion);
    REQUIRE(verRes.output.find("Aurora Player") != std::string::npos);
}

TEST_CASE("Slice 079: spaces, Unicode, and relative paths", "[app][cli]") {
    const std::filesystem::path cwd = std::filesystem::temp_directory_path() / "aurora_cli_cwd";
    const auto res =
        CliParser::parse({"aurora_desktop", "sub/my movie (2025).mkv", "日本語_clip.mp4"}, cwd);
    REQUIRE(res.ok);
    REQUIRE(res.options.targets.size() == 2);
    REQUIRE(res.options.targets[0].kind == CliTargetKind::LocalFile);
    REQUIRE(res.options.targets[0].resolved.find("my movie (2025).mkv") != std::string::npos);
    REQUIRE(res.options.targets[1].resolved.find("日本語_clip.mp4") != std::string::npos);
}

TEST_CASE("Slice 079: end-of-options prevents option injection", "[app][cli]") {
    const auto rejected = CliParser::parse({"aurora_desktop", "--unknown-flag"});
    REQUIRE_FALSE(rejected.ok);

    const auto dashFileRejected = CliParser::parse({"aurora_desktop", "-foo.mp4"});
    REQUIRE_FALSE(dashFileRejected.ok);

    const auto accepted = CliParser::parse({"aurora_desktop", "--fullscreen", "--", "-foo.mp4"},
                                           std::filesystem::temp_directory_path());
    REQUIRE(accepted.ok);
    REQUIRE(accepted.options.fullscreen);
    REQUIRE(accepted.options.targets.size() == 1);
    REQUIRE(accepted.options.targets[0].original == "-foo.mp4");
}

TEST_CASE("Slice 079: start time parsing and validation", "[app][cli]") {
    const auto secRes = CliParser::parse({"aurora_desktop", "--start=12.5"});
    REQUIRE(secRes.ok);
    REQUIRE(secRes.options.startSeconds.has_value());
    REQUIRE(*secRes.options.startSeconds == Catch::Approx(12.5));

    const auto mmssRes = CliParser::parse({"aurora_desktop", "--start", "02:30"});
    REQUIRE(mmssRes.ok);
    REQUIRE(*mmssRes.options.startSeconds == Catch::Approx(150.0));

    const auto hhmmssRes = CliParser::parse({"aurora_desktop", "--start=01:02:03.5"});
    REQUIRE(hhmmssRes.ok);
    REQUIRE(*hhmmssRes.options.startSeconds == Catch::Approx(3723.5));

    REQUIRE_FALSE(CliParser::parse({"aurora_desktop", "--start=-5"}).ok);
    REQUIRE_FALSE(CliParser::parse({"aurora_desktop", "--start=abc"}).ok);
    REQUIRE_FALSE(CliParser::parse({"aurora_desktop", "--start"}).ok);
}

TEST_CASE("Slice 079: scheme validation and length limits", "[app][cli]") {
    REQUIRE_FALSE(CliParser::parse({"aurora_desktop", "javascript:alert(1)"}).ok);
    REQUIRE_FALSE(CliParser::parse({"aurora_desktop", "intent://scan"}).ok);
    REQUIRE_FALSE(CliParser::parse({"aurora_desktop", "data:text/plain,hello"}).ok);

    const auto netRes = CliParser::parse({"aurora_desktop", "https://example.com/stream.m3u8",
                                          "--enqueue", "--paused", "--new-instance"});
    REQUIRE(netRes.ok);
    REQUIRE(netRes.options.enqueue);
    REQUIRE(netRes.options.paused);
    REQUIRE(netRes.options.newInstance);
    REQUIRE(netRes.options.targets.size() == 1);
    REQUIRE(netRes.options.targets[0].kind == CliTargetKind::NetworkUrl);
    REQUIRE(netRes.options.targets[0].requiresNetworkConfirmation);

    const std::string oversized(CliParser::kMaxArgLength + 1, 'a');
    REQUIRE_FALSE(CliParser::parse({"aurora_desktop", oversized}).ok);
    REQUIRE_FALSE(CliParser::parse({"aurora_desktop", std::string("bad\narg")}).ok);
}
