#pragma once

#include "aurora/app/ISettingsStore.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::app::playback {

struct AudioDeviceInfo {
    std::string id;
    std::string displayName;
    bool isDefault{false};
    bool supportsExclusive{false};
    std::uint32_t sampleRateHz{0};

    bool operator==(const AudioDeviceInfo&) const = default;
};

enum class AudioDisconnectPolicy : std::uint8_t {
    SwitchToDefault = 0,
    PausePlayback = 1,
};

enum class AudioAccessMode : std::uint8_t {
    Shared = 0,
    Exclusive = 1,
};

class IAudioDeviceBackend {
  public:
    virtual ~IAudioDeviceBackend() = default;

    [[nodiscard]] virtual std::vector<AudioDeviceInfo> enumerateDevices() const = 0;
    virtual bool applyOutputDevice(std::string_view deviceId, AudioAccessMode mode) = 0;
    [[nodiscard]] virtual bool supportsExclusiveMode() const noexcept = 0;
};

class AudioDeviceManager {
  public:
    static constexpr std::string_view kDefaultDeviceId = "auto";
    static constexpr std::string_view kPrefDeviceKey = "audio.preferredDeviceId";
    static constexpr std::string_view kPrefDisconnectPolicyKey = "audio.disconnectPolicy";
    static constexpr std::string_view kPrefAccessModeKey = "audio.accessMode";

    explicit AudioDeviceManager(IAudioDeviceBackend& backend,
                                ISettingsStore* settingsStore = nullptr);

    void loadPreferences();

    void refreshDevices(bool isPlaying = false, const std::function<void()>& pausePlayback = {});

    bool selectDevice(std::string_view deviceId);
    void setDisconnectPolicy(AudioDisconnectPolicy policy);
    bool setAccessMode(AudioAccessMode mode);

    [[nodiscard]] const std::vector<AudioDeviceInfo>& devices() const noexcept {
        return devices_;
    }
    [[nodiscard]] const std::string& preferredDeviceId() const noexcept {
        return preferredDeviceId_;
    }
    [[nodiscard]] const std::string& activeDeviceId() const noexcept {
        return activeDeviceId_;
    }
    [[nodiscard]] AudioDisconnectPolicy disconnectPolicy() const noexcept {
        return disconnectPolicy_;
    }
    [[nodiscard]] AudioAccessMode accessMode() const noexcept {
        return accessMode_;
    }
    [[nodiscard]] bool hasExclusiveModeOption() const noexcept;
    [[nodiscard]] bool hasNoAudioDevice() const noexcept {
        return devices_.empty();
    }
    [[nodiscard]] bool canContinueVideoPlayback() const noexcept {
        return true;
    }
    [[nodiscard]] const std::string& lastNotice() const noexcept {
        return lastNotice_;
    }
    void clearNotice() noexcept {
        lastNotice_.clear();
    }

  private:
    [[nodiscard]] const AudioDeviceInfo* findDevice(std::string_view id) const noexcept;
    [[nodiscard]] std::string resolveDefaultOrAuto() const;

    IAudioDeviceBackend& backend_;
    ISettingsStore* settingsStore_{nullptr};
    std::vector<AudioDeviceInfo> devices_;
    std::string preferredDeviceId_{std::string(kDefaultDeviceId)};
    std::string activeDeviceId_{std::string(kDefaultDeviceId)};
    std::uint32_t activeSampleRateHz_{0};
    AudioDisconnectPolicy disconnectPolicy_{AudioDisconnectPolicy::SwitchToDefault};
    AudioAccessMode accessMode_{AudioAccessMode::Shared};
    std::string lastNotice_;
};

} // namespace aurora::app::playback
