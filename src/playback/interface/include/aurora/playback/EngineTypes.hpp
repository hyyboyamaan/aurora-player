#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>

namespace aurora::playback {

struct LoadOptions {
    std::optional<std::chrono::milliseconds> startPosition{};
    bool startPaused{false};
    bool hardwareDecode{true};
};

enum class SeekMode : std::uint8_t {
    Absolute = 0,
    Relative = 1,
};

enum class SeekPrecision : std::uint8_t {
    Keyframe = 0,
    Exact = 1,
};

struct SeekRequest {
    SeekMode mode{SeekMode::Absolute};
    SeekPrecision precision{SeekPrecision::Keyframe};
    std::chrono::milliseconds offset{0};
};

using PropertyValue = std::variant<bool, std::int64_t, double, std::string>;

} // namespace aurora::playback
