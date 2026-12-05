#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace aurora::domain::playback {

enum class TrackKind : std::uint8_t {
    Video = 0,
    Audio = 1,
    Subtitle = 2,
};

[[nodiscard]] constexpr std::string_view toString(TrackKind kind) noexcept {
    switch (kind) {
    case TrackKind::Video:
        return "Video";
    case TrackKind::Audio:
        return "Audio";
    case TrackKind::Subtitle:
        return "Subtitle";
    }
    return "Audio";
}

struct TrackInfo {
    std::int64_t id{0};
    TrackKind kind{TrackKind::Audio};
    std::optional<std::string> language{};
    std::optional<std::string> title{};
    std::optional<std::string> codec{};
    bool isDefault{false};
    bool isForced{false};
    bool isExternal{false};
    bool isSelected{false};

    /// Safe, non-empty human-readable label for UI menus and diagnostics.
    [[nodiscard]] std::string displayName() const;

    bool operator==(const TrackInfo&) const = default;
};

} // namespace aurora::domain::playback
