#include "aurora/app/playback/M3uPlaylistCodec.hpp"

#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

using namespace aurora::app::playback;
using namespace aurora::domain::media;

TEST_CASE("Slice 059: M3U/M3U8 round-trip with Unicode paths, CRLF/LF, BOM, and relative export",
          "[m3u]") {
    const std::string raw = "\xEF\xBB\xBF#EXTM3U\r\n"
                            "#EXTINF:125,日本語トラック\r\n"
                            "subdir/movie file.mkv\r\n"
                            "#EXTINF:-1,Stream Sample\n"
                            "https://example.invalid/live.m3u8\n";

    M3uImportOptions opts;
    opts.baseDir = "/media/library";
    opts.untrustedSource = true;

    const M3uImportSummary imported = M3uPlaylistCodec::importM3u(raw, opts);
    REQUIRE(imported.skipped.empty());
    REQUIRE(imported.accepted.size() == 2);
    REQUIRE(imported.hasNetworkEntries);
    REQUIRE(imported.accepted[0].displayTitle() == "日本語トラック");
    REQUIRE(imported.accepted[0].locator().rawString() == "/media/library/subdir/movie file.mkv");
    REQUIRE(imported.accepted[0].duration().has_value());
    REQUIRE(imported.accepted[0].duration()->count() == 125000);
    REQUIRE(imported.accepted[1].locator().isNetworkUrl());

    M3uExportOptions expOpts;
    expOpts.baseDir = "/media/library";
    expOpts.preferRelativePaths = true;
    const auto exported = M3uPlaylistCodec::exportM3u(imported.accepted, expOpts);
    REQUIRE(exported.isOk());
    REQUIRE(exported.value().find("#EXTM3U") != std::string::npos);
    REQUIRE(exported.value().find("subdir/movie file.mkv") != std::string::npos);
    REQUIRE(exported.value().find("https://example.invalid/live.m3u8") != std::string::npos);
}

TEST_CASE("Slice 059: M3U rejects traversal, NUL, file:///etc/passwd, unsupported schemes, and "
          "huge playlists",
          "[m3u]") {
    std::string hostile = "#EXTM3U\n"
                          "../../etc/shadow\n"
                          "file:///etc/passwd\n"
                          "javascript:alert(1)\n"
                          "ok.mp4\n";
    hostile.push_back('a');
    hostile.push_back('\0');
    hostile += "b.mp4\n";

    M3uImportOptions opts;
    opts.baseDir = "/safe/dir";
    opts.untrustedSource = true;

    const M3uImportSummary summary = M3uPlaylistCodec::importM3u(hostile, opts);
    REQUIRE(summary.accepted.size() == 1);
    REQUIRE(summary.accepted[0].locator().rawString() == "/safe/dir/ok.mp4");
    REQUIRE(summary.skipped.size() == 4);

    // Empty playlist produces 0 accepted and 0 skipped.
    const M3uImportSummary empty = M3uPlaylistCodec::importM3u("", opts);
    REQUIRE(empty.accepted.empty());
    REQUIRE(empty.skipped.empty());

    // Huge playlist respects maxEntries cap.
    std::string huge = "#EXTM3U\n";
    for (int i = 0; i < 20; ++i) {
        huge += "track_" + std::to_string(i) + ".mp3\n";
    }
    opts.maxEntries = 5;
    const M3uImportSummary capped = M3uPlaylistCodec::importM3u(huge, opts);
    REQUIRE(capped.accepted.size() == 5);
    REQUIRE(capped.skipped.size() == 15);
}
