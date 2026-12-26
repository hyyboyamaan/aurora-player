#include "aurora/platform/DesktopMediaSession.hpp"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <vector>

using aurora::platform::DesktopMediaMetadata;
using aurora::platform::DesktopMediaSessionController;
using aurora::platform::DesktopMediaState;
using aurora::platform::IMediaSessionAdapter;
using aurora::platform::MediaPlaybackStatus;
using aurora::platform::MediaRemoteCommand;

namespace {

class FakeMediaSessionAdapter final : public IMediaSessionAdapter {
  public:
    bool initialize(CommandCallback onCommand) override {
        callback = std::move(onCommand);
        initialized = true;
        return true;
    }

    void shutdown() override {
        initialized = false;
    }

    void publishState(const DesktopMediaState& state) override {
        publishedStates.push_back(state);
    }

    void publishMetadata(const DesktopMediaMetadata& metadata) override {
        publishedMetadata.push_back(metadata);
    }

    void clearMetadata() override {
        ++clearCount;
    }

    void simulateRemoteCommand(MediaRemoteCommand cmd, std::int64_t argMs = 0) {
        if (callback) {
            callback(cmd, argMs);
        }
    }

    bool initialized{false};
    CommandCallback callback;
    std::vector<DesktopMediaState> publishedStates;
    std::vector<DesktopMediaMetadata> publishedMetadata;
    int clearCount{0};
};

} // namespace

TEST_CASE("Slice 082: desktop media session publishes only on state change and clears on stop",
          "[desktop_media_session]") {
    FakeMediaSessionAdapter fake;
    DesktopMediaSessionController ctrl(fake);

    std::vector<std::pair<MediaRemoteCommand, std::int64_t>> commands;
    REQUIRE(ctrl.start([&commands](MediaRemoteCommand cmd, std::int64_t arg) {
        commands.emplace_back(cmd, arg);
    }));
    REQUIRE(fake.initialized);

    DesktopMediaState playing{MediaPlaybackStatus::Playing, 1000, true, false, true};
    ctrl.onPlaybackStateChanged(playing);
    // Repeated tick with only positionMs changing must not spam OS session.
    playing.positionMs = 1500;
    ctrl.onPlaybackStateChanged(playing);
    REQUIRE(fake.publishedStates.size() == 1);

    // Explicit seek updates OS position.
    ctrl.onSeekCommitted(12000);
    REQUIRE(fake.publishedStates.size() == 2);
    REQUIRE(fake.publishedStates.back().positionMs == 12000);

    // Remote command forwarding.
    fake.simulateRemoteCommand(MediaRemoteCommand::Pause);
    fake.simulateRemoteCommand(MediaRemoteCommand::SeekAbsoluteMs, 45000);
    REQUIRE(commands.size() == 2);
    REQUIRE(commands[0].first == MediaRemoteCommand::Pause);
    REQUIRE(commands[1].first == MediaRemoteCommand::SeekAbsoluteMs);
    REQUIRE(commands[1].second == 45000);

    // Stop clears metadata.
    ctrl.onPlaybackStateChanged(
        DesktopMediaState{MediaPlaybackStatus::Stopped, 0, false, false, false});
    REQUIRE(fake.clearCount >= 1);
}

TEST_CASE("Slice 082: desktop media session honors privacy metadata toggle",
          "[desktop_media_session]") {
    FakeMediaSessionAdapter fake;
    DesktopMediaSessionController ctrl(fake);
    REQUIRE_FALSE(ctrl.exposeMetadata()); // Protective default: OFF

    REQUIRE(ctrl.start(nullptr));
    ctrl.onPlaybackStateChanged(
        DesktopMediaState{MediaPlaybackStatus::Playing, 0, true, true, true});
    ctrl.onMetadataChanged(DesktopMediaMetadata{"Secret Title", "Private Artist", "Album", 180000});

    REQUIRE(fake.publishedMetadata.size() == 1);
    REQUIRE(fake.publishedMetadata.back().title == "Aurora Player");
    REQUIRE(fake.publishedMetadata.back().artist.empty());

    ctrl.setExposeMetadata(true);
    REQUIRE(fake.publishedMetadata.size() == 2);
    REQUIRE(fake.publishedMetadata.back().title == "Secret Title");
    REQUIRE(fake.publishedMetadata.back().artist == "Private Artist");

    ctrl.setExposeMetadata(false);
    REQUIRE(fake.publishedMetadata.size() == 3);
    REQUIRE(fake.publishedMetadata.back().title == "Aurora Player");
}
