#include "aurora/platform/AndroidMediaSession.hpp"

namespace aurora::platform {

MediaServiceDecision MediaSessionPolicy::evaluate(const MediaSessionMetadata& meta,
                                                  const BackgroundAudioPolicy& policy,
                                                  bool inBackground, int androidApiLevel,
                                                  bool notificationPermissionGranted,
                                                  bool privacyHideLockScreenTitle) {
    MediaServiceDecision d;
    const bool allowBackground =
        meta.hasVideo ? policy.continueVideoAsAudioOnly : policy.continueAudioInBackground;
    const bool activeInBg = meta.isPlaying && inBackground && allowBackground;

    d.startForegroundService = activeInBg;
    d.stopForegroundService = !activeInBg;
    d.showNotification = activeInBg;
    d.holdWakelock = activeInBg;
    d.requestPostNotificationsPermission =
        (androidApiLevel >= 33) && !notificationPermissionGranted;
    d.lockScreenTitle = privacyHideLockScreenTitle ? std::string("Aurora Player") : meta.title;
    return d;
}

} // namespace aurora::platform
