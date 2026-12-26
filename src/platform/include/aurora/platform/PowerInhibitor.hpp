#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace aurora::platform {

enum class PowerPlaybackState : std::uint8_t {
    Idle = 0,
    Loading = 1,
    Playing = 2,
    Paused = 3,
    Stopped = 4,
    Ended = 5,
    Error = 6,
};

struct PowerInhibitPolicy {
    bool enabled{true};
    bool inhibitForAudioOnly{false};
};

class IPowerInhibitor {
  public:
    virtual ~IPowerInhibitor() = default;

    [[nodiscard]] virtual bool acquire(const std::string& reason) = 0;
    virtual void release() noexcept = 0;
};

/// Reference-counted, RAII-safe display/sleep inhibition coordinator.
/// Inhibits only while video is actively playing (or audio-only when configured),
/// releases on Pause/Stop/Ended/Error/destruction, and never blocks playback if
/// the OS inhibitor fails.
class PowerInhibitionController {
  public:
    explicit PowerInhibitionController(IPowerInhibitor& inhibitor, PowerInhibitPolicy policy = {});
    ~PowerInhibitionController();

    PowerInhibitionController(const PowerInhibitionController&) = delete;
    PowerInhibitionController& operator=(const PowerInhibitionController&) = delete;

    void updatePlaybackState(PowerPlaybackState state, bool hasVideo);
    void setPolicy(PowerInhibitPolicy policy);

    void acquireManualRef();
    void releaseManualRef();
    void releaseAll() noexcept;

    [[nodiscard]] bool isInhibited() const noexcept {
        return osHeld_;
    }
    [[nodiscard]] int activeRefCount() const noexcept {
        return manualRefCount_ + (playbackHeld_ ? 1 : 0);
    }
    [[nodiscard]] const PowerInhibitPolicy& policy() const noexcept {
        return policy_;
    }

  private:
    void syncOsState();

    IPowerInhibitor& inhibitor_;
    PowerInhibitPolicy policy_{};
    PowerPlaybackState lastState_{PowerPlaybackState::Idle};
    bool lastHasVideo_{false};
    bool playbackHeld_{false};
    int manualRefCount_{0};
    bool osHeld_{false};
};

[[nodiscard]] std::unique_ptr<IPowerInhibitor> createPlatformPowerInhibitor();

} // namespace aurora::platform
