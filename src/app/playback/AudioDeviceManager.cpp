#include "aurora/app/playback/AudioDeviceManager.hpp"

#include <algorithm>

namespace aurora::app::playback {

AudioDeviceManager::AudioDeviceManager(IAudioDeviceBackend& backend, ISettingsStore* settingsStore)
    : backend_(backend), settingsStore_(settingsStore) {
    loadPreferences();
}

void AudioDeviceManager::loadPreferences() {
    if (settingsStore_ == nullptr) {
        return;
    }
    if (const auto res = settingsStore_->get(kPrefDeviceKey);
        res.isOk() && res.value().has_value()) {
        if (const auto* id = std::get_if<std::string>(&*res.value());
            id != nullptr && !id->empty()) {
            preferredDeviceId_ = *id;
        }
    }
    if (const auto res = settingsStore_->get(kPrefDisconnectPolicyKey);
        res.isOk() && res.value().has_value()) {
        if (const auto* pol = std::get_if<std::int64_t>(&*res.value()); pol != nullptr) {
            disconnectPolicy_ = (*pol == 1) ? AudioDisconnectPolicy::PausePlayback
                                            : AudioDisconnectPolicy::SwitchToDefault;
        }
    }
    if (const auto res = settingsStore_->get(kPrefAccessModeKey);
        res.isOk() && res.value().has_value()) {
        if (const auto* mode = std::get_if<std::int64_t>(&*res.value()); mode != nullptr) {
            accessMode_ = (*mode == 1 && backend_.supportsExclusiveMode())
                              ? AudioAccessMode::Exclusive
                              : AudioAccessMode::Shared;
        }
    }
}

bool AudioDeviceManager::hasExclusiveModeOption() const noexcept {
    return backend_.supportsExclusiveMode();
}

const AudioDeviceInfo* AudioDeviceManager::findDevice(std::string_view id) const noexcept {
    for (const auto& dev : devices_) {
        if (dev.id == id) {
            return &dev;
        }
    }
    return nullptr;
}

std::string AudioDeviceManager::resolveDefaultOrAuto() const {
    for (const auto& dev : devices_) {
        if (dev.isDefault) {
            return dev.id;
        }
    }
    if (!devices_.empty()) {
        return devices_.front().id;
    }
    return std::string(kDefaultDeviceId);
}

void AudioDeviceManager::refreshDevices(bool isPlaying,
                                        const std::function<void()>& pausePlayback) {
    const std::string previousActive = activeDeviceId_;
    const std::uint32_t previousRate = activeSampleRateHz_;
    devices_ = backend_.enumerateDevices();

    if (devices_.empty()) {
        activeDeviceId_ = std::string(kDefaultDeviceId);
        activeSampleRateHz_ = 0;
        lastNotice_ = "No audio output device available; video playback continues without audio.";
        return;
    }

    const AudioDeviceInfo* activeInfo = findDevice(previousActive);
    const bool hadSpecificDevice = !previousActive.empty() && previousActive != kDefaultDeviceId;

    if (hadSpecificDevice && activeInfo == nullptr) {
        // Active device was unplugged or Bluetooth disconnected.
        if (disconnectPolicy_ == AudioDisconnectPolicy::PausePlayback && isPlaying &&
            pausePlayback) {
            pausePlayback();
            activeDeviceId_ = resolveDefaultOrAuto();
            const AudioDeviceInfo* fallbackInfo = findDevice(activeDeviceId_);
            activeSampleRateHz_ = fallbackInfo ? fallbackInfo->sampleRateHz : 0;
            backend_.applyOutputDevice(activeDeviceId_, accessMode_);
            lastNotice_ = "Audio device disconnected; playback paused.";
            return;
        }
        activeDeviceId_ = resolveDefaultOrAuto();
        const AudioDeviceInfo* fallbackInfo = findDevice(activeDeviceId_);
        activeSampleRateHz_ = fallbackInfo ? fallbackInfo->sampleRateHz : 0;
        backend_.applyOutputDevice(activeDeviceId_, accessMode_);
        lastNotice_ = "Audio device disconnected; switched to default audio output.";
        return;
    }

    if (activeInfo != nullptr && previousRate != 0 && activeInfo->sampleRateHz != 0 &&
        activeInfo->sampleRateHz != previousRate) {
        activeSampleRateHz_ = activeInfo->sampleRateHz;
        backend_.applyOutputDevice(activeDeviceId_, accessMode_);
        lastNotice_ = "Audio device sample rate changed; reinitialized output.";
        return;
    }

    // Try preferred device if available; otherwise fall back to default.
    if (preferredDeviceId_ != kDefaultDeviceId) {
        if (const AudioDeviceInfo* prefInfo = findDevice(preferredDeviceId_); prefInfo != nullptr) {
            activeDeviceId_ = prefInfo->id;
            activeSampleRateHz_ = prefInfo->sampleRateHz;
            backend_.applyOutputDevice(activeDeviceId_, accessMode_);
            return;
        }
    }

    activeDeviceId_ = resolveDefaultOrAuto();
    const AudioDeviceInfo* defInfo = findDevice(activeDeviceId_);
    activeSampleRateHz_ = defInfo ? defInfo->sampleRateHz : 0;
    backend_.applyOutputDevice(activeDeviceId_, accessMode_);
}

bool AudioDeviceManager::selectDevice(std::string_view deviceId) {
    if (deviceId.empty()) {
        return false;
    }
    if (deviceId == kDefaultDeviceId) {
        preferredDeviceId_ = std::string(kDefaultDeviceId);
        activeDeviceId_ = resolveDefaultOrAuto();
        if (const AudioDeviceInfo* info = findDevice(activeDeviceId_)) {
            activeSampleRateHz_ = info->sampleRateHz;
        }
        if (settingsStore_ != nullptr) {
            (void)settingsStore_->set(kPrefDeviceKey, preferredDeviceId_);
        }
        return backend_.applyOutputDevice(activeDeviceId_, accessMode_);
    }

    const AudioDeviceInfo* info = findDevice(deviceId);
    if (info == nullptr) {
        return false;
    }
    preferredDeviceId_ = info->id;
    activeDeviceId_ = info->id;
    activeSampleRateHz_ = info->sampleRateHz;
    if (settingsStore_ != nullptr) {
        (void)settingsStore_->set(kPrefDeviceKey, preferredDeviceId_);
    }
    return backend_.applyOutputDevice(activeDeviceId_, accessMode_);
}

void AudioDeviceManager::setDisconnectPolicy(AudioDisconnectPolicy policy) {
    disconnectPolicy_ = policy;
    if (settingsStore_ != nullptr) {
        (void)settingsStore_->set(
            kPrefDisconnectPolicyKey,
            static_cast<std::int64_t>(policy == AudioDisconnectPolicy::PausePlayback ? 1 : 0));
    }
}

bool AudioDeviceManager::setAccessMode(AudioAccessMode mode) {
    if (mode == AudioAccessMode::Exclusive && !backend_.supportsExclusiveMode()) {
        return false;
    }
    accessMode_ = mode;
    if (settingsStore_ != nullptr) {
        (void)settingsStore_->set(
            kPrefAccessModeKey,
            static_cast<std::int64_t>(mode == AudioAccessMode::Exclusive ? 1 : 0));
    }
    return backend_.applyOutputDevice(activeDeviceId_, accessMode_);
}

} // namespace aurora::app::playback
