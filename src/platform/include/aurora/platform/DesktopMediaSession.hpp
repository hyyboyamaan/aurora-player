#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace aurora::platform {

enum class MediaPlaybackStatus : std::uint8_t {
    Stopped = 0,
    Playing = 1,
    Paused = 2,
};

enum class MediaRemoteCommand : std::uint8_t {
    Play = 0,
    Pause = 1,
    TogglePlayPause = 2,
    Stop = 3,
    Next = 4,
    Previous = 5,
    SeekAbsoluteMs = 6,
};

struct DesktopMediaMetadata {
    std::string title;
    std::string artist;
    std::string album;
    std::int64_t durationMs{0};

    bool operator==(const DesktopMediaMetadata&) const = default;
};

struct DesktopMediaState {
    MediaPlaybackStatus status{MediaPlaybackStatus::Stopped};
    std::int64_t positionMs{0};
    bool canGoNext{false};
    bool canGoPrevious{false};
    bool canSeek{false};

    bool operator==(const DesktopMediaState&) const = default;
};

class IMediaSessionAdapter {
  public:
    using CommandCallback =
        std::function<void(MediaRemoteCommand command, std::int64_t argumentMs)>;

    virtual ~IMediaSessionAdapter() = default;

    virtual bool initialize(CommandCallback onCommand) = 0;
    virtual void shutdown() = 0;
    virtual void publishState(const DesktopMediaState& state) = 0;
    virtual void publishMetadata(const DesktopMediaMetadata& metadata) = 0;
    virtual void clearMetadata() = 0;
};

/// Coordinates desktop OS media controls (SMTC / MPRIS2 / MPNowPlayingInfoCenter)
/// behind IMediaSessionAdapter. Updates OS state only on state transitions or
/// explicit seeks (never in a hot loop), clears metadata on Stop, and defaults
/// OS metadata exposure to OFF for user privacy.
class DesktopMediaSessionController {
  public:
    static constexpr bool kDefaultExposeMetadata = false;

    explicit DesktopMediaSessionController(IMediaSessionAdapter& adapter,
                                           bool exposeMetadata = kDefaultExposeMetadata);
    ~DesktopMediaSessionController();

    DesktopMediaSessionController(const DesktopMediaSessionController&) = delete;
    DesktopMediaSessionController& operator=(const DesktopMediaSessionController&) = delete;

    bool start(IMediaSessionAdapter::CommandCallback onCommand);
    void stop();

    void onPlaybackStateChanged(const DesktopMediaState& state);
    void onMetadataChanged(const DesktopMediaMetadata& metadata);
    void onSeekCommitted(std::int64_t positionMs);

    void setExposeMetadata(bool expose);
    [[nodiscard]] bool exposeMetadata() const noexcept {
        return exposeMetadata_;
    }

  private:
    void pushEffectiveMetadata();

    IMediaSessionAdapter& adapter_;
    bool exposeMetadata_{kDefaultExposeMetadata};
    bool started_{false};
    bool hasPublishedState_{false};
    DesktopMediaState lastState_{};
    DesktopMediaMetadata rawMetadata_{};
    bool hasRawMetadata_{false};
};

[[nodiscard]] std::unique_ptr<IMediaSessionAdapter> createDefaultDesktopMediaSessionAdapter();

} // namespace aurora::platform
