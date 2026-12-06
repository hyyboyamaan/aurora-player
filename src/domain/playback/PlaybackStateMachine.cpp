#include "aurora/domain/playback/PlaybackStateMachine.hpp"

namespace aurora::domain::playback {

namespace {

using S = PlaybackState;
using E = PlaybackEvent;

// Exhaustive 7x10 transition table (parsed by tools/scripts/export-playback-states.py).
// clang-format off
constexpr std::array<TransitionRule, PlaybackStateMachine::kTableSize> kTransitionTable = {{
    // Idle
    {S::Idle, E::LoadRequested,    S::Loading},
    {S::Idle, E::Loaded,           std::nullopt},
    {S::Idle, E::PlayRequested,    std::nullopt},
    {S::Idle, E::PauseRequested,   std::nullopt},
    {S::Idle, E::BufferingStarted, std::nullopt},
    {S::Idle, E::BufferingEnded,   std::nullopt},
    {S::Idle, E::EndReached,       std::nullopt},
    {S::Idle, E::ErrorRaised,      S::Error},
    {S::Idle, E::StopRequested,    S::Idle},
    {S::Idle, E::Reset,            S::Idle},

    // Loading
    {S::Loading, E::LoadRequested,    S::Loading},
    {S::Loading, E::Loaded,           S::Playing},
    {S::Loading, E::PlayRequested,    std::nullopt},
    {S::Loading, E::PauseRequested,   std::nullopt},
    {S::Loading, E::BufferingStarted, S::Buffering},
    {S::Loading, E::BufferingEnded,   std::nullopt},
    {S::Loading, E::EndReached,       std::nullopt},
    {S::Loading, E::ErrorRaised,      S::Error},
    {S::Loading, E::StopRequested,    S::Idle},
    {S::Loading, E::Reset,            S::Idle},

    // Playing
    {S::Playing, E::LoadRequested,    S::Loading},
    {S::Playing, E::Loaded,           std::nullopt},
    {S::Playing, E::PlayRequested,    S::Playing},
    {S::Playing, E::PauseRequested,   S::Paused},
    {S::Playing, E::BufferingStarted, S::Buffering},
    {S::Playing, E::BufferingEnded,   std::nullopt},
    {S::Playing, E::EndReached,       S::Ended},
    {S::Playing, E::ErrorRaised,      S::Error},
    {S::Playing, E::StopRequested,    S::Idle},
    {S::Playing, E::Reset,            S::Idle},

    // Paused
    {S::Paused, E::LoadRequested,    S::Loading},
    {S::Paused, E::Loaded,           std::nullopt},
    {S::Paused, E::PlayRequested,    S::Playing},
    {S::Paused, E::PauseRequested,   S::Paused},
    {S::Paused, E::BufferingStarted, S::Buffering},
    {S::Paused, E::BufferingEnded,   std::nullopt},
    {S::Paused, E::EndReached,       S::Ended},
    {S::Paused, E::ErrorRaised,      S::Error},
    {S::Paused, E::StopRequested,    S::Idle},
    {S::Paused, E::Reset,            S::Idle},

    // Buffering
    {S::Buffering, E::LoadRequested,    S::Loading},
    {S::Buffering, E::Loaded,           std::nullopt},
    {S::Buffering, E::PlayRequested,    S::Buffering},
    {S::Buffering, E::PauseRequested,   S::Paused},
    {S::Buffering, E::BufferingStarted, S::Buffering},
    {S::Buffering, E::BufferingEnded,   S::Playing},
    {S::Buffering, E::EndReached,       S::Ended},
    {S::Buffering, E::ErrorRaised,      S::Error},
    {S::Buffering, E::StopRequested,    S::Idle},
    {S::Buffering, E::Reset,            S::Idle},

    // Ended (replay via PlayRequested -> Playing; next item via LoadRequested -> Loading)
    {S::Ended, E::LoadRequested,    S::Loading},
    {S::Ended, E::Loaded,           std::nullopt},
    {S::Ended, E::PlayRequested,    S::Playing},
    {S::Ended, E::PauseRequested,   std::nullopt},
    {S::Ended, E::BufferingStarted, std::nullopt},
    {S::Ended, E::BufferingEnded,   std::nullopt},
    {S::Ended, E::EndReached,       std::nullopt},
    {S::Ended, E::ErrorRaised,      S::Error},
    {S::Ended, E::StopRequested,    S::Idle},
    {S::Ended, E::Reset,            S::Idle},

    // Error (recovery: ONLY LoadRequested and Reset leave Error)
    {S::Error, E::LoadRequested,    S::Loading},
    {S::Error, E::Loaded,           std::nullopt},
    {S::Error, E::PlayRequested,    std::nullopt},
    {S::Error, E::PauseRequested,   std::nullopt},
    {S::Error, E::BufferingStarted, std::nullopt},
    {S::Error, E::BufferingEnded,   std::nullopt},
    {S::Error, E::EndReached,       std::nullopt},
    {S::Error, E::ErrorRaised,      std::nullopt},
    {S::Error, E::StopRequested,    std::nullopt},
    {S::Error, E::Reset,            S::Idle},
}};
// clang-format on

} // namespace

const std::array<TransitionRule, PlaybackStateMachine::kTableSize>&
PlaybackStateMachine::table() noexcept {
    return kTransitionTable;
}

errors::Result<Transition> PlaybackStateMachine::transition(PlaybackState current,
                                                            PlaybackEvent event) noexcept {
    for (const auto& rule : kTransitionTable) {
        if (rule.from == current && rule.event == event) {
            if (rule.to.has_value()) {
                return errors::Result<Transition>::ok(Transition{current, event, *rule.to});
            }
            return errors::Result<Transition>::err(errors::makeError(
                errors::ErrorCode::InternalInvalidState, "error.playback.invalid_transition",
                "invalid playback state transition"));
        }
    }
    return errors::Result<Transition>::err(
        errors::makeError(errors::ErrorCode::InternalInvalidState,
                          "error.playback.invalid_transition", "unknown state/event pair"));
}

} // namespace aurora::domain::playback
