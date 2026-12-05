#include "aurora/domain/media/MediaItem.hpp"
#include "aurora/domain/media/MediaLocator.hpp"
#include "aurora/domain/playlist/Playlist.hpp"
#include "aurora/domain/playlist/PlaylistSerializer.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <string>

using namespace aurora::domain::media;
using namespace aurora::domain::playlist;
using namespace std::chrono_literals;

TEST_CASE("Playlist round-trip preserves LocalPath, ContentUri, NetworkUrl, and Unicode", "[domain][playlist]") {
    Playlist pl;
    pl.id = "pl-favorites";
    pl.name = "お気に入り / Favorites 🎬";
    pl.createdAtEpochMs = 1700000000000LL;
    pl.modifiedAtEpochMs = 1700000100000LL;

    pl.entries.push_back(PlaylistEntry{
        MediaItem::create(
            "e1",
            MediaLocator::fromLocalPath("/home/user/音楽/track.flac").value(),
            "Track 日本語",
            185000ms
        )
            .value()
    });
    pl.entries.push_back(PlaylistEntry{
        MediaItem::create(
            "e2",
            MediaLocator::fromContentUri("content://media/external/video/99").value(),
            "Android Clip",
            std::nullopt
        )
            .value()
    });
    pl.entries.push_back(PlaylistEntry{
        MediaItem::create(
            "e3",
            MediaLocator::fromNetworkUrl("https://example.com/live.m3u8").value(),
            "Stream",
            0ms
        )
            .value()
    });

    const auto jsonRes = serializePlaylistToJson(pl);
    REQUIRE(jsonRes.isOk());

    const auto parsedRes = deserializePlaylistFromJson(jsonRes.value());
    REQUIRE(parsedRes.isOk());
    REQUIRE(parsedRes.value() == pl);
}

TEST_CASE("Playlist tolerates unknown fields and rejects unknown future schemaVersion", "[domain][playlist]") {
    const std::string withExtraFields = R"({
        "schemaVersion": 1,
        "id": "pl-1",
        "name": "Test",
        "extraRootField": {"nested": true},
        "entries": [
            {
                "id": "e1",
                "locatorKind": "local_path",
                "locator": "C:\\Videos\\demo.mkv",
                "displayTitle": "Demo",
                "unknownEntryField": 42
            }
        ]
    })";
    const auto okRes = deserializePlaylistFromJson(withExtraFields);
    REQUIRE(okRes.isOk());
    REQUIRE(okRes.value().entries.size() == 1);
    REQUIRE(okRes.value().entries[0].item.locator().isLocalPath());

    const std::string futureSchema = R"({
        "schemaVersion": 99,
        "id": "pl-future",
        "name": "Future",
        "entries": []
    })";
    const auto futureRes = deserializePlaylistFromJson(futureSchema);
    REQUIRE(futureRes.isErr());
}

TEST_CASE("Playlist rejects malformed JSON, embedded NUL, path traversal, and oversize inputs", "[domain][playlist]") {
    REQUIRE(deserializePlaylistFromJson("{bad json").isErr());
    REQUIRE(deserializePlaylistFromJson("{\"schemaVersion\":1}").isErr());
    REQUIRE(deserializePlaylistFromJson("{\"schemaVersion\":1,\"id\":\"a\\u0000b\",\"name\":\"n\",\"entries\":[]}").isErr());

    // Relative path traversal rejected
    const std::string traversal = R"({
        "schemaVersion": 1,
        "id": "pl-trav",
        "name": "Trav",
        "entries": [
            {"id": "e1", "locatorKind": "local_path", "locator": "../../etc/passwd", "displayTitle": "x"}
        ]
    })";
    REQUIRE(deserializePlaylistFromJson(traversal).isErr());

    // Oversize name rejected
    Playlist oversizeName;
    oversizeName.id = "pl-big";
    oversizeName.name = std::string(PlaylistLimits::kMaxNameLength + 1, 'x');
    REQUIRE(Playlist::create(oversizeName).isErr());

    // Oversize entry count rejected
    Playlist tooMany;
    tooMany.id = "pl-many";
    tooMany.name = "Many";
    const auto sampleItem = MediaItem::create(
                                "e",
                                MediaLocator::fromLocalPath("/a/b.mp4").value(),
                                "T"
    )
                                .value();
    tooMany.entries.assign(PlaylistLimits::kMaxEntries + 1, PlaylistEntry{sampleItem});
    REQUIRE(Playlist::create(tooMany).isErr());
}
