#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <chrono>
#include <cstdint>
#include <optional>

namespace aurora::domain::playback {

enum class AbLoopPhase : std::uint8_t {
    Inactive = 0,
    PointASet = 1,
    Active = 2,
};

struct AbLoopState {
    AbLoopPhase phase{AbLoopPhase::Inactive};
    std::optional<std::chrono::milliseconds> pointA{};
    std::optional<std::chrono::milliseconds> pointB{};

    bool operator==(const AbLoopState&) const = default;
};

class AbLoopModel {
  public:
    static constexpr std::chrono::milliseconds kMinLoopLength{250};

    [[nodiscard]] const AbLoopState& state() const noexcept {
        return state_;
    }

    errors::Result<void> setA(std::chrono::milliseconds pos,
                              std::optional<std::chrono::milliseconds> duration) noexcept;
    errors::Result<void> setB(std::chrono::milliseconds pos,
                              std::optional<std::chrono::milliseconds> duration) noexcept;
    errors::Result<void> cycle(std::chrono::milliseconds pos,
                               std::optional<std::chrono::milliseconds> duration) noexcept;
    void clear() noexcept;

    [[nodiscard]] std::optional<std::chrono::milliseconds>
    shouldWrapToA(std::chrono::milliseconds currentPos) const noexcept;

  private:
    static std::chrono::milliseconds
    clampToDuration(std::chrono::milliseconds pos,
                    std::optional<std::chrono::milliseconds> duration) noexcept;

    AbLoopState state_{};
};

} // namespace aurora::domain::playback
