#pragma once

#include <cstdint>
#include <string>

namespace aurora::platform {

struct MediaSessionMetadata {
    std::string title;
    std::string artist;
    std::int64_t durationMs{0};
    std::int64_t positionMs{0};
    bool isPlaying{false};
    bool hasVideo{false};
};

struct BackgroundAudioPolicy {
    bool continueAudioInBackground{true};
    bool continueVideoAsAudioOnly{false};
};

struct MediaServiceDecision {
    bool startForegroundService{false};
    bool stopForegroundService{false};
    bool showNotification{false};
    bool requestPostNotificationsPermission{false};
    bool holdWakelock{false};
    std::string lockScreenTitle;
};

class MediaSessionPolicy {
  public:
    [[nodiscard]] static MediaServiceDecision evaluate(const MediaSessionMetadata& meta,
                                                       const BackgroundAudioPolicy& policy,
                                                       bool inBackground, int androidApiLevel,
                                                       bool notificationPermissionGranted,
                                                       bool privacyHideLockScreenTitle = false);
};

} // namespace aurora::platform
