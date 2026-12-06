#include "fakes/InMemoryAppFakes.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <string>
#include <vector>

using namespace aurora::app;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;
using namespace aurora::domain::playlist;
using namespace aurora::tests::app;
using namespace std::chrono_literals;

TEST_CASE("FakePlaybackService and stores satisfy application interface contracts",
          "[app][app_interfaces]") {
    FakePlaybackService svc;
    bool called = false;
    const auto loc = MediaLocator::fromLocalPath("/media/test.mkv").value();

    svc.open(PlaybackOpenRequest{loc, 5000ms, false}, [&](auto res) {
        called = true;
        REQUIRE(res.isOk());
    });
    REQUIRE(called);
    REQUIRE(svc.state() == PlaybackState::Playing);
    REQUIRE(svc.position().position == 5000ms);

    svc.seek(PlaybackSeekTarget{true, false, 2000ms}, [](auto res) { REQUIRE(res.isOk()); });
    REQUIRE(svc.position().position == 7000ms);

    FakeRecentMediaStore recent;
    const auto item = MediaItem::create("m1", loc, "Test").value();
    REQUIRE(recent.recordPlayed(RecentMediaEntry{item, 1000, 7000ms}).isOk());
    REQUIRE(recent.listRecent(10).value().size() == 1);

    FakeSettingsStore settings;
    REQUIRE(settings.set("volume", 0.8).isOk());
    REQUIRE(settings.contains("volume"));
    REQUIRE(std::get<double>(settings.get("volume").value().value()) == 0.8);

    FakePlaylistStore playlists;
    Playlist pl = Playlist::create(Playlist{.id = "p1", .name = "Mix"}).value();
    REQUIRE(playlists.save(pl).isOk());
    REQUIRE(playlists.load("p1").isOk());
    REQUIRE(playlists.list().value().size() == 1);

    FakeFileOpener opener;
    opener.setNextResult(aurora::domain::errors::Result<std::vector<MediaLocator>>::ok({loc}));
    std::vector<MediaLocator> opened;
    opener.openFiles(FileOpenMode::SingleMedia, [&](auto res) {
        REQUIRE(res.isOk());
        opened = res.value();
    });
    REQUIRE(opened.size() == 1);

    FakeAppClock clock;
    clock.advance(500);
    REQUIRE(clock.steadyNowMs() == 500);

    FakeIdGenerator ids;
    REQUIRE(ids.nextId() == "id-1");
    REQUIRE(ids.nextId() == "id-2");

    FakePlatformInfo platform;
    REQUIRE(platform.osName() == "test-os");
    REQUIRE_FALSE(platform.isMobile());
}
