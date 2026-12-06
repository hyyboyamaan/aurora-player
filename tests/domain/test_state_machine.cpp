#include "aurora/domain/playback/PlaybackStateMachine.hpp"

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <optional>
#include <set>
#include <utility>

using namespace aurora::domain::errors;
using namespace aurora::domain::playback;

TEST_CASE("PlaybackStateMachine enumerates all 7x10 state-event pairs deterministically",
          "[domain][state_machine]") {
    using S = PlaybackState;
    using E = PlaybackEvent;

    struct ExpectedCell {
        S from;
        E event;
        std::optional<S> expectedTo;
    };

    constexpr std::array<ExpectedCell, 70> kExpected = {{
        // Idle
        {S::Idle, E::LoadRequested, S::Loading},
        {S::Idle, E::Loaded, std::nullopt},
        {S::Idle, E::PlayRequested, std::nullopt},
        {S::Idle, E::PauseRequested, std::nullopt},
        {S::Idle, E::BufferingStarted, std::nullopt},
        {S::Idle, E::BufferingEnded, std::nullopt},
        {S::Idle, E::EndReached, std::nullopt},
        {S::Idle, E::ErrorRaised, S::Error},
        {S::Idle, E::StopRequested, S::Idle},
        {S::Idle, E::Reset, S::Idle},

        // Loading
        {S::Loading, E::LoadRequested, S::Loading},
        {S::Loading, E::Loaded, S::Playing},
        {S::Loading, E::PlayRequested, std::nullopt},
        {S::Loading, E::PauseRequested, std::nullopt},
        {S::Loading, E::BufferingStarted, S::Buffering},
        {S::Loading, E::BufferingEnded, std::nullopt},
        {S::Loading, E::EndReached, std::nullopt},
        {S::Loading, E::ErrorRaised, S::Error},
        {S::Loading, E::StopRequested, S::Idle},
        {S::Loading, E::Reset, S::Idle},

        // Playing
        {S::Playing, E::LoadRequested, S::Loading},
        {S::Playing, E::Loaded, std::nullopt},
        {S::Playing, E::PlayRequested, S::Playing},
        {S::Playing, E::PauseRequested, S::Paused},
        {S::Playing, E::BufferingStarted, S::Buffering},
        {S::Playing, E::BufferingEnded, std::nullopt},
        {S::Playing, E::EndReached, S::Ended},
        {S::Playing, E::ErrorRaised, S::Error},
        {S::Playing, E::StopRequested, S::Idle},
        {S::Playing, E::Reset, S::Idle},

        // Paused
        {S::Paused, E::LoadRequested, S::Loading},
        {S::Paused, E::Loaded, std::nullopt},
        {S::Paused, E::PlayRequested, S::Playing},
        {S::Paused, E::PauseRequested, S::Paused},
        {S::Paused, E::BufferingStarted, S::Buffering},
        {S::Paused, E::BufferingEnded, std::nullopt},
        {S::Paused, E::EndReached, S::Ended},
        {S::Paused, E::ErrorRaised, S::Error},
        {S::Paused, E::StopRequested, S::Idle},
        {S::Paused, E::Reset, S::Idle},

        // Buffering
        {S::Buffering, E::LoadRequested, S::Loading},
        {S::Buffering, E::Loaded, std::nullopt},
        {S::Buffering, E::PlayRequested, S::Buffering},
        {S::Buffering, E::PauseRequested, S::Paused},
        {S::Buffering, E::BufferingStarted, S::Buffering},
        {S::Buffering, E::BufferingEnded, S::Playing},
        {S::Buffering, E::EndReached, S::Ended},
        {S::Buffering, E::ErrorRaised, S::Error},
        {S::Buffering, E::StopRequested, S::Idle},
        {S::Buffering, E::Reset, S::Idle},

        // Ended
        {S::Ended, E::LoadRequested, S::Loading},
        {S::Ended, E::Loaded, std::nullopt},
        {S::Ended, E::PlayRequested, S::Playing},
        {S::Ended, E::PauseRequested, std::nullopt},
        {S::Ended, E::BufferingStarted, std::nullopt},
        {S::Ended, E::BufferingEnded, std::nullopt},
        {S::Ended, E::EndReached, std::nullopt},
        {S::Ended, E::ErrorRaised, S::Error},
        {S::Ended, E::StopRequested, S::Idle},
        {S::Ended, E::Reset, S::Idle},

        // Error
        {S::Error, E::LoadRequested, S::Loading},
        {S::Error, E::Loaded, std::nullopt},
        {S::Error, E::PlayRequested, std::nullopt},
        {S::Error, E::PauseRequested, std::nullopt},
        {S::Error, E::BufferingStarted, std::nullopt},
        {S::Error, E::BufferingEnded, std::nullopt},
        {S::Error, E::EndReached, std::nullopt},
        {S::Error, E::ErrorRaised, std::nullopt},
        {S::Error, E::StopRequested, std::nullopt},
        {S::Error, E::Reset, S::Idle},
    }};

    std::set<std::pair<PlaybackState, PlaybackEvent>> seen;
    for (const auto& cell : kExpected) {
        seen.emplace(cell.from, cell.event);
        const auto res = PlaybackStateMachine::transition(cell.from, cell.event);
        if (cell.expectedTo.has_value()) {
            REQUIRE(res.isOk());
            REQUIRE(res.value().from == cell.from);
            REQUIRE(res.value().event == cell.event);
            REQUIRE(res.value().to == *cell.expectedTo);
        } else {
            REQUIRE(res.isErr());
            REQUIRE(res.error().code == ErrorCode::InternalInvalidState);
        }
    }
    REQUIRE(seen.size() == PlaybackStateMachine::kTableSize);
}

TEST_CASE("PlaybackStateMachine Error recovery and Ended replay-vs-next rules",
          "[domain][state_machine]") {
    // Only LoadRequested and Reset leave Error
    REQUIRE(PlaybackStateMachine::transition(PlaybackState::Error, PlaybackEvent::LoadRequested)
                .value()
                .to == PlaybackState::Loading);
    REQUIRE(
        PlaybackStateMachine::transition(PlaybackState::Error, PlaybackEvent::Reset).value().to ==
        PlaybackState::Idle);
    REQUIRE(PlaybackStateMachine::transition(PlaybackState::Error, PlaybackEvent::PlayRequested)
                .isErr());
    REQUIRE(PlaybackStateMachine::transition(PlaybackState::Error, PlaybackEvent::StopRequested)
                .isErr());

    // Ended: PlayRequested replays, LoadRequested loads next
    REQUIRE(PlaybackStateMachine::transition(PlaybackState::Ended, PlaybackEvent::PlayRequested)
                .value()
                .to == PlaybackState::Playing);
    REQUIRE(PlaybackStateMachine::transition(PlaybackState::Ended, PlaybackEvent::LoadRequested)
                .value()
                .to == PlaybackState::Loading);
}
