#pragma once

#include <functional>
#include <vector>

namespace aurora::app {

enum class AppActivityState {
    ForegroundPlaying,
    ForegroundIdle,
    BackgroundAudio,
    BackgroundIdle,
};

struct ActivityWorkloadPolicy final {
    bool allowLibraryScans{false};
    bool allowThumbnailing{false};
    bool allowVisualization{false};
    bool allowStatsPolling{false};
    bool allowUiAnimations{false};
    bool allowBackgroundAudio{false};

    [[nodiscard]] bool operator==(const ActivityWorkloadPolicy&) const = default;
};

class AppActivityController final {
  public:
    using Listener = std::function<void(AppActivityState, const ActivityWorkloadPolicy&)>;

    void updateSignals(bool foreground, bool playing, bool audioOnly, bool batterySaver);
    void addListener(Listener listener);

    [[nodiscard]] AppActivityState state() const noexcept {
        return state_;
    }
    [[nodiscard]] const ActivityWorkloadPolicy& policy() const noexcept {
        return policy_;
    }
    [[nodiscard]] bool batterySaver() const noexcept {
        return batterySaver_;
    }

  private:
    [[nodiscard]] static AppActivityState computeState(bool foreground, bool playing,
                                                       bool audioOnly) noexcept;
    [[nodiscard]] static ActivityWorkloadPolicy computePolicy(AppActivityState state,
                                                              bool batterySaver) noexcept;

    bool foreground_{true};
    bool playing_{false};
    bool audioOnly_{false};
    bool batterySaver_{false};
    AppActivityState state_{AppActivityState::ForegroundIdle};
    ActivityWorkloadPolicy policy_{computePolicy(AppActivityState::ForegroundIdle, false)};
    std::vector<Listener> listeners_;
};

} // namespace aurora::app
