#include "aurora/platform/AndroidLifecycle.hpp"

namespace aurora::platform {

AndroidLifecycleActions AndroidLifecycleMapper::onEvent(AndroidLifecycleEvent ev) noexcept {
    AndroidLifecycleActions out;
    out.immersiveBarsHidden = immersiveEnabled_;
    out.lockLandscape = (orientationPolicy_ == OrientationPolicy::VideoLandscapeLock) && hasVideo_;
    out.shouldRecreateEngine = false;

    switch (ev) {
    case AndroidLifecycleEvent::Pause:
        inBackground_ = true;
        if (wasPlaying_ && hasVideo_ && backgroundVideoPolicy_ == BackgroundVideoPolicy::Pause) {
            out.shouldPausePlayback = true;
            pausedByLifecycle_ = true;
        }
        break;
    case AndroidLifecycleEvent::Stop:
        inBackground_ = true;
        out.shouldPersistPosition = true;
        if (wasPlaying_ && hasVideo_ && backgroundVideoPolicy_ == BackgroundVideoPolicy::Pause &&
            !pausedByLifecycle_) {
            out.shouldPausePlayback = true;
            pausedByLifecycle_ = true;
        }
        break;
    case AndroidLifecycleEvent::Resume:
        inBackground_ = false;
        if (pausedByLifecycle_) {
            out.shouldAutoResumePlayback = true;
            pausedByLifecycle_ = false;
        }
        break;
    case AndroidLifecycleEvent::Destroy:
        out.shouldPersistPosition = true;
        pausedByLifecycle_ = false;
        break;
    case AndroidLifecycleEvent::ConfigChanged:
        // Engine survives configuration/rotation changes without recreation.
        out.shouldRecreateEngine = false;
        break;
    case AndroidLifecycleEvent::LowMemoryRestore:
        out.shouldRecreateEngine = false;
        break;
    }
    return out;
}

} // namespace aurora::platform
