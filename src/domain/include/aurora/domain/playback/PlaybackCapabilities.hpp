#pragma once

#include <cstdint>

namespace aurora::domain::playback {

enum class PlaybackCapability : std::uint32_t {
    None = 0,
    Seek = 1U << 0U,
    Speed = 1U << 1U,
    FrameStep = 1U << 2U,
    HardwareDecode = 1U << 3U,
    AudioDeviceSelect = 1U << 4U,
    SubtitleDelay = 1U << 5U,
    Equalizer = 1U << 6U,
    VideoAdjust = 1U << 7U,
    ExternalSubtitles = 1U << 8U,
    AudioTrackSelect = 1U << 9U,
    SubtitleTrackSelect = 1U << 10U,
    PitchCorrection = 1U << 11U,
    Gapless = 1U << 12U,
};

[[nodiscard]] constexpr PlaybackCapability operator|(PlaybackCapability lhs,
                                                     PlaybackCapability rhs) noexcept {
    return static_cast<PlaybackCapability>(static_cast<std::uint32_t>(lhs) |
                                           static_cast<std::uint32_t>(rhs));
}

[[nodiscard]] constexpr PlaybackCapability operator&(PlaybackCapability lhs,
                                                     PlaybackCapability rhs) noexcept {
    return static_cast<PlaybackCapability>(static_cast<std::uint32_t>(lhs) &
                                           static_cast<std::uint32_t>(rhs));
}

class PlaybackCapabilities {
  public:
    constexpr PlaybackCapabilities() noexcept = default;
    constexpr explicit PlaybackCapabilities(std::uint32_t mask) noexcept : mask_(mask) {}
    constexpr PlaybackCapabilities(PlaybackCapability cap) noexcept
        : mask_(static_cast<std::uint32_t>(cap)) {}

    [[nodiscard]] static constexpr PlaybackCapabilities none() noexcept {
        return PlaybackCapabilities{0U};
    }

    [[nodiscard]] static constexpr PlaybackCapabilities allMvpDesktop() noexcept {
        return PlaybackCapabilities{static_cast<std::uint32_t>(
            PlaybackCapability::Seek | PlaybackCapability::Speed | PlaybackCapability::FrameStep |
            PlaybackCapability::HardwareDecode | PlaybackCapability::AudioDeviceSelect |
            PlaybackCapability::SubtitleDelay | PlaybackCapability::Equalizer |
            PlaybackCapability::VideoAdjust | PlaybackCapability::ExternalSubtitles |
            PlaybackCapability::AudioTrackSelect | PlaybackCapability::SubtitleTrackSelect |
            PlaybackCapability::PitchCorrection)};
    }

    [[nodiscard]] constexpr bool has(PlaybackCapability cap) const noexcept {
        const auto bit = static_cast<std::uint32_t>(cap);
        return (mask_ & bit) == bit;
    }

    constexpr void set(PlaybackCapability cap, bool enabled = true) noexcept {
        const auto bit = static_cast<std::uint32_t>(cap);
        if (enabled) {
            mask_ |= bit;
        } else {
            mask_ &= ~bit;
        }
    }

    [[nodiscard]] constexpr PlaybackCapabilities with(PlaybackCapability cap) const noexcept {
        return PlaybackCapabilities{mask_ | static_cast<std::uint32_t>(cap)};
    }

    [[nodiscard]] constexpr PlaybackCapabilities without(PlaybackCapability cap) const noexcept {
        return PlaybackCapabilities{mask_ & ~static_cast<std::uint32_t>(cap)};
    }

    [[nodiscard]] constexpr std::uint32_t rawMask() const noexcept {
        return mask_;
    }

    bool operator==(const PlaybackCapabilities&) const = default;

  private:
    std::uint32_t mask_{0U};
};

} // namespace aurora::domain::playback
