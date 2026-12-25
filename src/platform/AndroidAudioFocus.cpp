#include "aurora/platform/AndroidAudioFocus.hpp"

namespace aurora::platform {

AudioFocusDecision AudioFocusMapper::onFocusEvent(AudioFocusEvent ev) noexcept {
    AudioFocusDecision d;
    switch (ev) {
    case AudioFocusEvent::Loss:
    case AudioFocusEvent::BecomingNoisy:
        if (isPlaying_) {
            d.pausePlayback = true;
            isPlaying_ = false;
            pausedByFocus_ = true;
        }
        if (ducked_) {
            d.restoreVolume = true;
            d.volumeMultiplier = 1.0;
            ducked_ = false;
        }
        break;
    case AudioFocusEvent::LossTransient:
        if (isPlaying_) {
            d.pausePlayback = true;
            isPlaying_ = false;
            pausedByFocus_ = true;
        }
        break;
    case AudioFocusEvent::LossTransientCanDuck:
        if (isPlaying_ && !ducked_) {
            d.duckVolume = true;
            d.volumeMultiplier = kDuckMultiplier;
            ducked_ = true;
        }
        break;
    case AudioFocusEvent::Gain:
        if (ducked_) {
            d.restoreVolume = true;
            d.volumeMultiplier = 1.0;
            ducked_ = false;
        }
        if (pausedByFocus_ && !userManualPause_) {
            d.resumePlayback = true;
            isPlaying_ = true;
            pausedByFocus_ = false;
        }
        break;
    }
    return d;
}

} // namespace aurora::platform
