#include "aurora/domain/errors/Redaction.hpp"
#include "aurora/domain/logging/LogSinks.hpp"

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace aurora::domain::errors;
using namespace aurora::domain::logging;

} // namespace

TEST_CASE("Slice 130: Redacting structured logging and diagnostic export", "[logging_redaction]") {
    SECTION("property-like randomized paths, UNC, file URIs, and credentials are redacted") {
        std::mt19937 rng(42);
        const std::vector<std::string> secrets{"s3cr3tToken99", "p@ss%2Fword!", "bearerXYZ123"};
        const std::vector<std::string> paths{
            R"(C:\Users\Alice\Videos\private_movie.mkv)",
            R"(\\fileserver\media\secret\clip.mp4)",
            "file:///home/alice/Music/demo%20track.flac",
            "/home/alice/Documents/subtitles.ass",
            "~/Downloads/trailer.webm",
        };

        for (std::size_t i = 0; i < 20; ++i) {
            const auto& p = paths[i % paths.size()];
            const auto& s = secrets[rng() % secrets.size()];
            const std::string line =
                "open failed path=" + p + " Authorization: Bearer " + s + " token=" + s;
            const std::string redacted = redactSensitiveText(line);
            REQUIRE(redacted.find("Alice") == std::string::npos);
            REQUIRE(redacted.find("alice") == std::string::npos);
            REQUIRE(redacted.find("fileserver") == std::string::npos);
            REQUIRE(redacted.find(s) == std::string::npos);
        }

        REQUIRE(
            redactUrlToSchemeHost("https://user:pass@media.example.com:8443/stream?token=abc") ==
            "https://media.example.com:8443");
    }

    SECTION(
        "rotating JSON-lines logger defaults to Warn, supports per-category levels, and rotates") {
        const auto dir = std::filesystem::temp_directory_path() / "aurora_slice130_logs";
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);

        const auto logPath = dir / "aurora.jsonl";
        RotatingJsonFileLogger logger(logPath, LogLevel::Warn, 256, 2);
        REQUIRE(logger.minLevel() == LogLevel::Warn);

        // Info suppressed by default Warn level
        logger.log(LogLevel::Info, "ui.shell", "info hidden");
        REQUIRE_FALSE(std::filesystem::exists(logPath));

        logger.setCategoryLevel("playback.core", LogLevel::Debug);
        for (int i = 0; i < 10; ++i) {
            logger.log(LogLevel::Debug, "playback.core",
                       R"(opened C:\Users\Bob\clip.mkv with token=topsecret)",
                       {LogField{"url", "https://user:pw@cdn.example.org/video.mp4"}});
        }

        REQUIRE(std::filesystem::exists(logPath));
        REQUIRE(std::filesystem::exists(logPath.string() + ".1"));

        std::ifstream ifs(logPath);
        const std::string content((std::istreambuf_iterator<char>(ifs)),
                                  std::istreambuf_iterator<char>());
        REQUIRE(content.find("Bob") == std::string::npos);
        REQUIRE(content.find("topsecret") == std::string::npos);
        REQUIRE(content.find("cdn.example.org") == std::string::npos);
        REQUIRE(content.find("<redacted-path>") != std::string::npos);
        REQUIRE(content.find("<redacted-url>") != std::string::npos);

        std::filesystem::remove_all(dir, ec);
    }

    SECTION("mpv log routing and diagnostic export preview redact secrets") {
        InMemoryLogger mem(LogLevel::Info);
        routeMpvLogLine(mem, LogLevel::Warn, R"(cplayer: Opening C:\Users\Private\film.mkv)");
        REQUIRE(mem.records().size() == 1);
        REQUIRE(mem.records()[0].message.find("Private") == std::string::npos);

        const auto preview = DiagnosticExportBuilder::buildPreview(
            mem.records(), {{"api_token", "super-secret-value"}, {"volume", "80"}}, "libmpv 0.42.0",
            false);
        REQUIRE(preview.safeSettings[0].second == "<redacted>");
        REQUIRE(preview.safeSettings[1].second == "80");
        REQUIRE(preview.warningBanner.find("redacted") != std::string::npos);
    }
}
