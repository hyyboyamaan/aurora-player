#include "aurora/app/playback/ActionRegistry.hpp"
#include "aurora/app/playback/PlaybackService.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "aurora/domain/playback/ChapterInfo.hpp"
#include "fakes/InMemoryAppFakes.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace aurora::domain::logging;
using namespace aurora::domain::playback;
using namespace aurora::app::playback;

TEST_CASE("Slice 096: ChapterInfo normalization handles malformed inputs safely",
          "[playback][chapters]") {
    NullLogger logger;
    std::vector<ChapterInfo> raw{
        {0, "Beyond", std::chrono::milliseconds{15000}, std::nullopt},
        {1, "", std::chrono::milliseconds{5000}, std::chrono::milliseconds{12000}},
        {2, "Intro\x01\x02", std::chrono::milliseconds{-100}, std::chrono::milliseconds{6000}},
        {3, "DuplicateStart", std::chrono::milliseconds{5000}, std::chrono::milliseconds{7000}},
    };

    const auto norm = normalizeChapters(raw, std::chrono::milliseconds{10000}, logger);
    REQUIRE(norm.size() == 2);
    REQUIRE(norm[0].index == 0);
    REQUIRE(norm[0].title == "Intro");
    REQUIRE(norm[0].startTime == std::chrono::milliseconds{0});
    REQUIRE(norm[0].endTime == std::chrono::milliseconds{5000});

    REQUIRE(norm[1].index == 1);
    REQUIRE(norm[1].title == "Chapter 2");
    REQUIRE(norm[1].startTime == std::chrono::milliseconds{5000});
    REQUIRE(norm[1].endTime == std::chrono::milliseconds{10000});

    REQUIRE(currentChapterIndex(norm, std::chrono::milliseconds{0}) == 0);
    REQUIRE(currentChapterIndex(norm, std::chrono::milliseconds{5000}) == 1);
}

TEST_CASE("Slice 096: ActionRegistry includes chapter navigation PgUp/PgDown shortcuts",
          "[playback][chapters]") {
    ActionRegistry reg;
    REQUIRE(reg.primaryShortcut("playback.chapter_previous") == "PgUp");
    REQUIRE(reg.primaryShortcut("playback.chapter_next") == "PgDown");

    ActionContext noChapters;
    noChapters.hasMedia = true;
    noChapters.hasChapters = false;
    REQUIRE_FALSE(reg.isActionEnabled("playback.chapter_next", noChapters));

    ActionContext withChapters;
    withChapters.hasMedia = true;
    withChapters.hasChapters = true;
    REQUIRE(reg.isActionEnabled("playback.chapter_next", withChapters));
}
