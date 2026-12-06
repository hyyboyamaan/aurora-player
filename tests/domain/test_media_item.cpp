#include "aurora/domain/media/MediaItem.hpp"
#include "aurora/domain/media/MediaLocator.hpp"
#include "aurora/domain/media/MediaMetadata.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <string>
#include <vector>

using namespace aurora::domain::media;
using namespace std::chrono_literals;

TEST_CASE("MediaLocator enforces tagged union and rejects invalid inputs", "[domain][media_item]") {
    REQUIRE(MediaLocator::fromLocalPath("").isErr());
    REQUIRE(MediaLocator::fromLocalPath(std::string("a\0b", 3)).isErr());
    // Content URI must never be stored as LocalPath
    REQUIRE(MediaLocator::fromLocalPath("content://media/external/video/42").isErr());
    REQUIRE(MediaLocator::fromLocalPath("CONTENT://media/external/video/42").isErr());

    const auto local = MediaLocator::fromLocalPath(R"(C:\Videos\clip.mkv)");
    REQUIRE(local.isOk());
    REQUIRE(local.value().isLocalPath());
    REQUIRE(local.value().asLocalPath() != nullptr);
    REQUIRE(local.value().asContentUri() == nullptr);

    REQUIRE(MediaLocator::fromContentUri("").isErr());
    REQUIRE(MediaLocator::fromContentUri("content://").isErr());
    REQUIRE(MediaLocator::fromContentUri("/storage/emulated/0/a.mp4").isErr());
    const auto content = MediaLocator::fromContentUri("content://media/external/video/42");
    REQUIRE(content.isOk());
    REQUIRE(content.value().isContentUri());
    REQUIRE(content.value().asContentUri()->uri == "content://media/external/video/42");

    REQUIRE(MediaLocator::fromNetworkUrl("").isErr());
    REQUIRE(MediaLocator::fromNetworkUrl("http://").isErr());
    REQUIRE(MediaLocator::fromNetworkUrl("file:///tmp/a.mp4").isErr());
    REQUIRE(MediaLocator::fromNetworkUrl("content://a/b").isErr());
    const auto net = MediaLocator::fromNetworkUrl("https://example.com/stream.m3u8");
    REQUIRE(net.isOk());
    REQUIRE(net.value().isNetworkUrl());
}

TEST_CASE("MediaItem enforces invariants and value equality", "[domain][media_item]") {
    const auto locA = MediaLocator::fromLocalPath("/media/song.flac").value();
    const auto locB = MediaLocator::fromLocalPath("/media/song.flac").value();

    REQUIRE(MediaItem::create("", locA, "Title").isErr());
    REQUIRE(MediaItem::create(std::string("id\0x", 4), locA, "Title").isErr());
    REQUIRE(MediaItem::create("id-1", locA, std::string("bad\0title", 9)).isErr());
    REQUIRE(MediaItem::create("id-1", locA, "Title", -1ms).isErr());

    const auto itemA = MediaItem::create("id-1", locA, "Song", 0ms);
    const auto itemB = MediaItem::create("id-1", locB, "Song", 0ms);
    REQUIRE(itemA.isOk());
    REQUIRE(itemB.isOk());
    REQUIRE(itemA.value() == itemB.value());
}

TEST_CASE("MediaMetadata supports empty, Unicode UTF-8, and very long strings",
          "[domain][media_item]") {
    // Empty metadata is valid
    const auto empty = MediaMetadata::create(MediaMetadata{});
    REQUIRE(empty.isOk());
    REQUIRE_FALSE(empty.value().title.has_value());

    // Unicode UTF-8 + very long strings
    const std::string longTitle(100000, 'a');
    const std::string unicodeArtist = "宇多田ヒカル / فيروز / 🎬";
    MediaMetadata rich;
    rich.title = longTitle;
    rich.artist = unicodeArtist;
    rich.album = "Album 2026";
    rich.year = 2026;
    rich.container = "matroska";
    rich.duration = 245000ms;
    rich.streams = StreamSummary{1, 2, 3};
    rich.chapters = {ChapterPlaceholder{"Intro", 0ms}, ChapterPlaceholder{"Chapter 2", 60000ms}};

    const auto richRes = MediaMetadata::create(rich);
    REQUIRE(richRes.isOk());
    REQUIRE(richRes.value().title == longTitle);
    REQUIRE(richRes.value().artist == unicodeArtist);

    // Embedded NUL and negative durations rejected
    MediaMetadata badNul;
    badNul.title = std::string("a\0b", 3);
    REQUIRE(MediaMetadata::create(badNul).isErr());

    MediaMetadata badDur;
    badDur.duration = -5ms;
    REQUIRE(MediaMetadata::create(badDur).isErr());

    MediaMetadata badChapter;
    badChapter.chapters = {ChapterPlaceholder{"Bad", -1ms}};
    REQUIRE(MediaMetadata::create(badChapter).isErr());
}
