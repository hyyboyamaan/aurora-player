#include "aurora/catalog/ShowsAndAutoplay.hpp"

#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

namespace {

using namespace aurora::catalog;

} // namespace

TEST_CASE("Slice 170: Show episode parsing, natural ordering, and autoplay state machine",
          "[shows]") {
    SECTION("bounded parser handles SxxExx, 1x02, specials, Unicode, and huge adversarial names") {
        const auto p1 = parseEpisodeFilename("Show.Name.S02E10.mkv");
        REQUIRE(p1.valid);
        REQUIRE(p1.season == 2);
        REQUIRE(p1.episode == 10);

        const auto p2 = parseEpisodeFilename("Café Anime 1x03 [1080p].mkv");
        REQUIRE(p2.valid);
        REQUIRE(p2.season == 1);
        REQUIRE(p2.episode == 3);

        const auto spec = parseEpisodeFilename("Show.S00E01.Special.mkv");
        REQUIRE(spec.valid);
        REQUIRE(spec.isSpecial);

        const std::string huge(2048, 'A');
        REQUIRE_FALSE(parseEpisodeFilename(huge).valid);
    }

    SECTION("numeric-aware natural ordering and manual show override") {
        std::vector<EpisodeEntry> eps{
            {"id-10", "/shows/a", "Ep.S01E10.mkv", "", 0, 0},
            {"id-2", "/shows/a", "Ep.S01E02.mkv", "", 0, 0},
            {"id-1", "/shows/a", "Ep.S01E01.mkv", "", 0, 0},
        };
        const auto ordered = orderShowEpisodes(eps, true);
        REQUIRE(ordered[0].mediaId == "id-1");
        REQUIRE(ordered[1].mediaId == "id-2");
        REQUIRE(ordered[2].mediaId == "id-10");
    }

    SECTION("autoplay state machine honors RepeatOne, countdown, and cancellation") {
        NextEpisodeAutoplay ap;
        ap.setMode(AutoplayMode::Auto);

        ap.onEpisodeEnded(true, true, 1000, 5000);
        REQUIRE(ap.state() == AutoplayState::Idle);

        ap.onEpisodeEnded(true, false, 1000, 5000);
        REQUIRE(ap.state() == AutoplayState::Countdown);
        ap.tick(5999);
        REQUIRE(ap.state() == AutoplayState::Countdown);
        ap.tick(6000);
        REQUIRE(ap.state() == AutoplayState::AdvanceTriggered);

        ap.reset();
        ap.onEpisodeEnded(true, false, 10'000, 5000);
        ap.cancel();
        REQUIRE(ap.state() == AutoplayState::Cancelled);
        ap.tick(20'000);
        REQUIRE(ap.state() == AutoplayState::Cancelled);
    }
}
