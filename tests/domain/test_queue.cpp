#include "aurora/domain/media/MediaItem.hpp"
#include "aurora/domain/media/MediaLocator.hpp"
#include "aurora/domain/queue/PlaybackQueue.hpp"

#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace aurora::domain::media;
using namespace aurora::domain::queue;

namespace {

MediaItem makeItem(const std::string& id) {
    return MediaItem::create(id, MediaLocator::fromLocalPath("/media/" + id + ".mkv").value(),
                             "Title " + id)
        .value();
}

struct RecordingObserver final : public IQueueObserver {
    int queueChanged{0};
    int currentChanged{0};
    int repeatChanged{0};
    int shuffleChanged{0};
    std::optional<std::size_t> lastIndex{std::nullopt};

    void onQueueChanged() override {
        ++queueChanged;
    }
    void onCurrentIndexChanged(std::optional<std::size_t> newIndex) override {
        ++currentChanged;
        lastIndex = newIndex;
    }
    void onRepeatModeChanged(RepeatMode) override {
        ++repeatChanged;
    }
    void onShuffleChanged(bool) override {
        ++shuffleChanged;
    }
};

} // namespace

TEST_CASE("PlaybackQueue handles empty and single-item boundaries", "[domain][queue]") {
    PlaybackQueue q;
    REQUIRE(q.empty());
    REQUIRE_FALSE(q.next().has_value());
    REQUIRE_FALSE(q.previous().has_value());

    const auto id1 = q.add(makeItem("a"));
    const auto id2 = q.add(makeItem("a")); // duplicate MediaItem allowed
    REQUIRE(id1 != id2);
    REQUIRE(q.size() == 2);

    q.clear();
    REQUIRE(q.empty());

    q.add(makeItem("only"));
    REQUIRE(q.setCurrentIndex(0).isOk());
    REQUIRE_FALSE(q.next().has_value()); // RepeatMode::Off stops at end
    REQUIRE(q.setCurrentIndex(0).isOk());
    REQUIRE_FALSE(q.previous().has_value()); // RepeatMode::Off stops at start
}

TEST_CASE("PlaybackQueue repeat modes Off, One, and All behave deterministically",
          "[domain][queue]") {
    PlaybackQueue q;
    q.add(makeItem("1"));
    q.add(makeItem("2"));
    q.add(makeItem("3"));

    // RepeatMode::One
    q.setRepeatMode(RepeatMode::One);
    REQUIRE(q.setCurrentIndex(1).isOk());
    REQUIRE(q.next() == 1);
    REQUIRE(q.previous() == 1);

    // RepeatMode::All wraps both directions
    q.setRepeatMode(RepeatMode::All);
    REQUIRE(q.setCurrentIndex(2).isOk());
    REQUIRE(q.next() == 0);
    REQUIRE(q.previous() == 2);

    // RepeatMode::Off steps cleanly and stops at bounds
    q.setRepeatMode(RepeatMode::Off);
    REQUIRE(q.setCurrentIndex(0).isOk());
    REQUIRE(q.next() == 1);
    REQUIRE(q.next() == 2);
    REQUIRE_FALSE(q.next().has_value());
}

TEST_CASE("PlaybackQueue seeded shuffle is reproducible and preserves played history",
          "[domain][queue]") {
    PlaybackQueue q1;
    PlaybackQueue q2;
    for (int i = 0; i < 6; ++i) {
        q1.add(makeItem("track-" + std::to_string(i)));
        q2.add(makeItem("track-" + std::to_string(i)));
    }
    REQUIRE(q1.setCurrentIndex(2).isOk());
    REQUIRE(q2.setCurrentIndex(2).isOk());

    constexpr std::uint64_t kSeed = 123456789ULL;
    q1.setShuffle(true, kSeed);
    q2.setShuffle(true, kSeed);

    REQUIRE(q1.shuffleOrder() == q2.shuffleOrder());
    REQUIRE(q1.shuffleOrder().front() == 2); // keeps currently playing item at front

    std::vector<std::size_t> played{2};
    while (auto nxt = q1.next()) {
        played.push_back(*nxt);
    }
    REQUIRE(played == q1.shuffleOrder());

    // Walking backward via previous() walks exact played history
    REQUIRE(q1.setCurrentIndex(played.back()).isOk());
    std::vector<std::size_t> reversed{played.back()};
    while (auto prev = q1.previous()) {
        reversed.push_back(*prev);
    }
    std::reverse(reversed.begin(), reversed.end());
    REQUIRE(reversed == played);
}

TEST_CASE("PlaybackQueue remove-current, move-while-playing, and observer notifications",
          "[domain][queue]") {
    PlaybackQueue q;
    RecordingObserver obs;
    q.addObserver(&obs);

    const auto id0 = q.add(makeItem("0"));
    const auto id1 = q.add(makeItem("1"));
    const auto id2 = q.add(makeItem("2"));
    REQUIRE(q.setCurrentIndex(1).isOk());
    REQUIRE(q.currentEntry()->entryId == id1);

    // Move-while-playing: moving current item from 1 -> 2 keeps id1 selected
    REQUIRE(q.move(1, 2).isOk());
    REQUIRE(q.currentIndex() == 2);
    REQUIRE(q.currentEntry()->entryId == id1);

    // Removing an item before current decrements currentIndex and keeps id1 selected
    REQUIRE(q.removeAt(0).isOk()); // entries now: [id2, id1]
    REQUIRE(q.currentIndex() == 1);
    REQUIRE(q.currentEntry()->entryId == id1);
    REQUIRE(q.entries()[0].entryId == id2);
    REQUIRE(id0 != id1);

    // Removing current when it is last in RepeatMode::Off stops
    REQUIRE(q.removeAt(1).isOk());
    REQUIRE_FALSE(q.currentIndex().has_value());

    // Removing current when it is last in RepeatMode::All wraps to 0
    q.add(makeItem("3"));
    q.setRepeatMode(RepeatMode::All);
    REQUIRE(q.setCurrentIndex(1).isOk());
    REQUIRE(q.removeAt(1).isOk());
    REQUIRE(q.currentIndex() == 0);

    REQUIRE(obs.queueChanged > 0);
    REQUIRE(obs.currentChanged > 0);
    REQUIRE(obs.repeatChanged == 1);
}
