#include "aurora/app/playback/AudioDeviceManager.hpp"
#include "fakes/InMemoryAppFakes.hpp"

#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

using aurora::app::playback::AudioAccessMode;
using aurora::app::playback::AudioDeviceInfo;
using aurora::app::playback::AudioDeviceManager;
using aurora::app::playback::AudioDisconnectPolicy;
using aurora::app::playback::IAudioDeviceBackend;
using aurora::tests::app::FakeSettingsStore;

namespace {

class MockAudioDeviceBackend final : public IAudioDeviceBackend {
  public:
    std::vector<AudioDeviceInfo> enumerateDevices() const override {
        return availableDevices;
    }

    bool applyOutputDevice(std::string_view deviceId, AudioAccessMode mode) override {
        appliedDeviceId = std::string(deviceId);
        appliedMode = mode;
        ++applyCalls;
        return true;
    }

    bool supportsExclusiveMode() const noexcept override {
        return exclusiveSupported;
    }

    std::vector<AudioDeviceInfo> availableDevices;
    bool exclusiveSupported{false};
    std::string appliedDeviceId;
    AudioAccessMode appliedMode{AudioAccessMode::Shared};
    int applyCalls{0};
};

} // namespace

TEST_CASE("Slice 081: device enumeration, selection persistence, and fallback",
          "[app][audio_devices]") {
    MockAudioDeviceBackend backend;
    backend.availableDevices = {
        {"wasapi/{speakers}", "Speakers (Realtek)", true, false, 48000},
        {"wasapi/{headphones}", "USB DAC Headphones", false, true, 96000},
    };
    FakeSettingsStore settings;

    AudioDeviceManager mgr(backend, &settings);
    mgr.refreshDevices();
    REQUIRE(mgr.activeDeviceId() == "wasapi/{speakers}");
    REQUIRE(mgr.selectDevice("wasapi/{headphones}"));
    REQUIRE(mgr.preferredDeviceId() == "wasapi/{headphones}");
    REQUIRE(backend.appliedDeviceId == "wasapi/{headphones}");

    // Reload from persisted settings when preferred device is temporarily missing.
    backend.availableDevices = {
        {"wasapi/{speakers}", "Speakers (Realtek)", true, false, 48000},
    };
    AudioDeviceManager reloaded(backend, &settings);
    reloaded.refreshDevices();
    REQUIRE(reloaded.preferredDeviceId() == "wasapi/{headphones}");
    REQUIRE(reloaded.activeDeviceId() == "wasapi/{speakers}");

    // Reconnect preferred device -> automatically restores it.
    backend.availableDevices.push_back(
        {"wasapi/{headphones}", "USB DAC Headphones", false, true, 96000});
    reloaded.refreshDevices();
    REQUIRE(reloaded.activeDeviceId() == "wasapi/{headphones}");
}

TEST_CASE("Slice 081: hot-unplug recovery and sample-rate change handling",
          "[app][audio_devices]") {
    MockAudioDeviceBackend backend;
    backend.availableDevices = {
        {"wasapi/{speakers}", "Speakers", true, false, 48000},
        {"wasapi/{bt}", "Bluetooth Headset", false, false, 44100},
    };
    FakeSettingsStore settings;
    AudioDeviceManager mgr(backend, &settings);
    mgr.refreshDevices();
    REQUIRE(mgr.selectDevice("wasapi/{bt}"));

    // Sample-rate change on active device -> reinitializes with notice.
    backend.availableDevices[1].sampleRateHz = 48000;
    mgr.refreshDevices(true);
    REQUIRE(mgr.lastNotice().find("sample rate") != std::string::npos);

    // Policy = SwitchToDefault on Bluetooth disconnect.
    mgr.clearNotice();
    backend.availableDevices.pop_back();
    bool paused = false;
    mgr.refreshDevices(true, [&paused]() { paused = true; });
    REQUIRE_FALSE(paused);
    REQUIRE(mgr.activeDeviceId() == "wasapi/{speakers}");
    REQUIRE(mgr.lastNotice().find("switched to default") != std::string::npos);

    // Policy = PausePlayback on unplug.
    backend.availableDevices.push_back({"wasapi/{usb}", "USB Headset", false, false, 48000});
    mgr.refreshDevices();
    REQUIRE(mgr.selectDevice("wasapi/{usb}"));
    mgr.setDisconnectPolicy(AudioDisconnectPolicy::PausePlayback);
    backend.availableDevices.pop_back();
    mgr.refreshDevices(true, [&paused]() { paused = true; });
    REQUIRE(paused);
    REQUIRE(mgr.lastNotice().find("paused") != std::string::npos);
}

TEST_CASE("Slice 081: no-audio-device and exclusive mode capability gating",
          "[app][audio_devices]") {
    MockAudioDeviceBackend backend;
    backend.exclusiveSupported = false;
    AudioDeviceManager mgr(backend);
    REQUIRE_FALSE(mgr.hasExclusiveModeOption());
    REQUIRE_FALSE(mgr.setAccessMode(AudioAccessMode::Exclusive));

    // Empty device list: video playback must remain unblocked.
    mgr.refreshDevices();
    REQUIRE(mgr.hasNoAudioDevice());
    REQUIRE(mgr.canContinueVideoPlayback());
    REQUIRE(mgr.lastNotice().find("No audio output device") != std::string::npos);

    backend.exclusiveSupported = true;
    backend.availableDevices = {{"wasapi/{dac}", "DAC", true, true, 96000}};
    mgr.refreshDevices();
    REQUIRE(mgr.hasExclusiveModeOption());
    REQUIRE(mgr.setAccessMode(AudioAccessMode::Exclusive));
    REQUIRE(backend.appliedMode == AudioAccessMode::Exclusive);
}
