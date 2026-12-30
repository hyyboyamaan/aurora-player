#include "aurora/app/AppActivityPolicy.hpp"
#include "aurora/domain/media/MediaItem.hpp"
#include "aurora/domain/media/MediaLocator.hpp"
#include "aurora/domain/perf/MemoryBudgets.hpp"
#include "aurora/domain/playback/PlaybackStateMachine.hpp"
#include "aurora/domain/queue/PlaybackQueue.hpp"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <random>
#include <string>

namespace {

using namespace aurora::app;
using namespace aurora::domain::media;
using namespace aurora::domain::perf;
using namespace aurora::domain::playback;
using namespace aurora::domain::queue;

} // namespace

TEST_CASE("Slice 141: Seeded soak runner executes randomized action sequences cleanly",
          "[soak_smoke]") {
    constexpr std::uint32_t kSeed = 141'2026U;
    constexpr int kSteps = 5'000;
    constexpr std::uint64_t kBudgetBytes = 8192ULL;

    std::mt19937 rng(kSeed);
    PlaybackState state = PlaybackState::Idle;
    PlaybackQueue queue;
    queue.setRepeatMode(RepeatMode::All);
    BoundedLruByteCache<std::string, int> cache(kBudgetBytes);
    AppActivityController activity;

    for (int i = 0; i < 16; ++i) {
        auto loc = MediaLocator::fromLocalPath("/media/track_" + std::to_string(i) + ".mkv");
        REQUIRE(loc.isOk());
        auto item = MediaItem::create("item-" + std::to_string(i), loc.value(),
                                      "Track " + std::to_string(i), std::nullopt);
        REQUIRE(item.isOk());
        queue.add(item.value());
    }
    REQUIRE(queue.setCurrentIndex(0).isOk());

    for (int step = 0; step < kSteps; ++step) {
        const std::uint32_t action = rng() % 6U;
        switch (action) {
        case 0: {
            if (auto r = PlaybackStateMachine::transition(state, PlaybackEvent::LoadRequested);
                r.isOk()) {
                state = r.value().to;
            }
            if (auto r = PlaybackStateMachine::transition(state, PlaybackEvent::Loaded); r.isOk()) {
                state = r.value().to;
            }
            if (auto r = PlaybackStateMachine::transition(state, PlaybackEvent::PlayRequested);
                r.isOk()) {
                state = r.value().to;
            }
            break;
        }
        case 1:
            if (auto r = PlaybackStateMachine::transition(state, PlaybackEvent::PauseRequested);
                r.isOk()) {
                state = r.value().to;
            }
            break;
        case 2:
            if (auto r = PlaybackStateMachine::transition(state, PlaybackEvent::StopRequested);
                r.isOk()) {
                state = r.value().to;
            }
            break;
        case 3:
            (void)queue.next();
            break;
        case 4:
            cache.put("frame_" + std::to_string(step % 128), step, 256);
            break;
        case 5:
            activity.updateSignals((step % 2) == 0, (step % 3) == 0, true, (step % 5) == 0);
            break;
        }
        REQUIRE(cache.currentBytes() <= kBudgetBytes);
    }

    SUCCEED();
}
