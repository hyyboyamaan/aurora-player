#include "aurora/domain/playback/PlaybackCapabilities.hpp"
#include "aurora/domain/playback/PlaybackError.hpp"
#include "aurora/domain/playback/PlaybackPosition.hpp"
#include "aurora/domain/playback/PlaybackState.hpp"
#include "aurora/domain/playback/TrackInfo.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <string>

using namespace aurora::domain::playback;
using namespace aurora::domain::errors;
using namespace aurora::domain::media;
using namespace std::chrono_literals;

TEST_CASE("PlaybackState exposes expected values", "[domain][playback_models]") {
    REQUIRE(toString(PlaybackState::Idle) == "Idle");
    REQUIRE(toString(PlaybackState::Loading) == "Loading");
    REQUIRE(toString(PlaybackState::Playing) == "Playing");
    REQUIRE(toString(PlaybackState::Paused) == "Paused");
    REQUIRE(toString(PlaybackState::Buffering) == "Buffering");
    REQUIRE(toString(PlaybackState::Ended) == "Ended");
    REQUIRE(toString(PlaybackState::Error) == "Error");
}

TEST_CASE("PlaybackPosition handles unknown duration and zero-length safely", "[domain][playback_models]") {
    // Unknown duration (live/stream)
    const auto live = PlaybackPosition::create(45000ms, std::nullopt);
    REQUIRE_FALSE(live.isKnownDuration());
    REQUIRE_FALSE(live.isZeroLength());
    REQUIRE_FALSE(live.progressRatio().has_value());
    REQUIRE(live.progressRatioOrZero() == 0.0);
    REQUIRE_FALSE(live.remaining().has_value());

    // Zero-length media never divides by zero
    const auto zeroLen = PlaybackPosition::create(500ms, 0ms);
    REQUIRE_FALSE(zeroLen.isKnownDuration());
    REQUIRE(zeroLen.isZeroLength());
    REQUIRE_FALSE(zeroLen.progressRatio().has_value());
    REQUIRE(zeroLen.progressRatioOrZero() == 0.0);
    REQUIRE(zeroLen.remaining() == 0ms);

    // Negative values clamp to 0ms
    const auto clamped = PlaybackPosition::create(-100ms, 1000ms);
    REQUIRE(clamped.position == 0ms);
    REQUIRE(clamped.progressRatio().value() == 0.0);
    REQUIRE(clamped.remaining() == 1000ms);

    // Normal & over-duration clamping
    const auto mid = PlaybackPosition::create(500ms, 1000ms);
    REQUIRE(mid.isKnownDuration());
    REQUIRE(std::abs(mid.progressRatio().value() - 0.5) < 1e-9);
    REQUIRE(mid.remaining() == 500ms);

    const auto over = PlaybackPosition::create(1500ms, 1000ms);
    REQUIRE(over.progressRatio().value() == 1.0);
    REQUIRE(over.remaining() == 0ms);
}

TEST_CASE("TrackInfo displayName formats metadata and flags safely", "[domain][playback_models]") {
    TrackInfo minimal{.id = 2, .kind = TrackKind::Subtitle};
    REQUIRE(minimal.displayName() == "Subtitle Track #2");

    TrackInfo rich{
        .id = 1,
        .kind = TrackKind::Audio,
        .language = "jpn",
        .title = "Japanese 5.1",
        .codec = "FLAC",
        .isDefault = true,
        .isForced = false,
        .isExternal = true,
        .isSelected = true,
    };
    REQUIRE(rich.displayName() == "Japanese 5.1 (jpn, FLAC) [Default] [External]");
}

TEST_CASE("PlaybackError preserves Error redaction and adds media context", "[domain][playback_models]") {
    const PlaybackError err{
        .error = makeError(
            ErrorCode::PlaybackOpenFailed,
            "error.playback.open_failed",
            R"(failed to open C:\Users\alice\secret.mkv)",
            false
        ),
        .mediaItemId = "item-42",
        .locatorKind = LocatorKind::LocalPath,
    };

    const std::string formatted = err.format();
    REQUIRE(formatted.find("alice") == std::string::npos);
    REQUIRE(formatted.find("media_id=item-42") != std::string::npos);
    REQUIRE(formatted.find("locator_kind=LocalPath") != std::string::npos);
}

TEST_CASE("PlaybackCapabilities supports flag combinations", "[domain][playback_models]") {
    auto caps = PlaybackCapabilities::none();
    REQUIRE_FALSE(caps.has(PlaybackCapability::Seek));

    caps = caps.with(PlaybackCapability::Seek).with(PlaybackCapability::Speed);
    REQUIRE(caps.has(PlaybackCapability::Seek));
    REQUIRE(caps.has(PlaybackCapability::Speed));
    REQUIRE_FALSE(caps.has(PlaybackCapability::FrameStep));

    caps = caps.without(PlaybackCapability::Speed);
    REQUIRE(caps.has(PlaybackCapability::Seek));
    REQUIRE_FALSE(caps.has(PlaybackCapability::Speed));

    const auto desktop = PlaybackCapabilities::allMvpDesktop();
    REQUIRE(desktop.has(PlaybackCapability::HardwareDecode));
    REQUIRE(desktop.has(PlaybackCapability::SubtitleDelay));
    REQUIRE(desktop.has(PlaybackCapability::Equalizer));
    REQUIRE(desktop.has(PlaybackCapability::VideoAdjust));
}
