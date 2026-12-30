#include "aurora/domain/playback/AbLoopModel.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <algorithm>

namespace aurora::domain::playback {

using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::makeError;
using aurora::domain::errors::Result;

std::chrono::milliseconds
AbLoopModel::clampToDuration(std::chrono::milliseconds pos,
                             std::optional<std::chrono::milliseconds> duration) noexcept {
    auto clamped = std::max(std::chrono::milliseconds{0}, pos);
    if (duration.has_value() && *duration > std::chrono::milliseconds{0}) {
        clamped = std::min(clamped, *duration);
    }
    return clamped;
}

Result<void> AbLoopModel::setA(std::chrono::milliseconds pos,
                               std::optional<std::chrono::milliseconds> duration) noexcept {
    const auto a = clampToDuration(pos, duration);
    state_.pointA = a;
    if (state_.pointB.has_value()) {
        if (*state_.pointB < a) {
            std::swap(state_.pointA, state_.pointB);
        }
        if ((*state_.pointB - *state_.pointA) < kMinLoopLength) {
            state_.pointB.reset();
            state_.phase = AbLoopPhase::PointASet;
        } else {
            state_.phase = AbLoopPhase::Active;
        }
    } else {
        state_.phase = AbLoopPhase::PointASet;
    }
    return Result<void>::ok();
}

Result<void> AbLoopModel::setB(std::chrono::milliseconds pos,
                               std::optional<std::chrono::milliseconds> duration) noexcept {
    if (!state_.pointA.has_value()) {
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.playback.abloop_no_a",
                                           "Point A must be set before Point B", false));
    }
    auto a = *state_.pointA;
    auto b = clampToDuration(pos, duration);
    if (b < a) {
        std::swap(a, b);
    }
    if ((b - a) < kMinLoopLength) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.playback.abloop_too_short",
                                           "A-B loop must be at least 250 ms", false));
    }
    state_.pointA = a;
    state_.pointB = b;
    state_.phase = AbLoopPhase::Active;
    return Result<void>::ok();
}

Result<void> AbLoopModel::cycle(std::chrono::milliseconds pos,
                                std::optional<std::chrono::milliseconds> duration) noexcept {
    switch (state_.phase) {
    case AbLoopPhase::Inactive:
        return setA(pos, duration);
    case AbLoopPhase::PointASet:
        return setB(pos, duration);
    case AbLoopPhase::Active:
        clear();
        return Result<void>::ok();
    }
    return Result<void>::ok();
}

void AbLoopModel::clear() noexcept {
    state_ = AbLoopState{};
}

std::optional<std::chrono::milliseconds>
AbLoopModel::shouldWrapToA(std::chrono::milliseconds currentPos) const noexcept {
    if (state_.phase != AbLoopPhase::Active || !state_.pointA.has_value() ||
        !state_.pointB.has_value()) {
        return std::nullopt;
    }
    if (currentPos >= *state_.pointB) {
        return state_.pointA;
    }
    return std::nullopt;
}

} // namespace aurora::domain::playback
