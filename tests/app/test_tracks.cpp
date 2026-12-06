#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/app/playback/PlaybackService.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "fakes/InMemoryAppFakes.hpp"
#include "support/MockEngine.hpp"

#include <catch2/catch_test_macros.hpp>
#include <optional>
#include <string>
#include <vector>

using namespace aurora::app;
using namespace aurora::app::concurrency;
using namespace aurora::app::playback;
using namespace aurora::app::storage;
using namespace aurora::domain::errors;
using namespace aurora::domain::logging;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;
using namespace aurora::tests::app;
using namespace aurora::tests::playback;

namespace {

class AlwaysExistsFs final : public IFileSystem {
  public:
    bool exists(std::string_view) const noexcept override {
        return true;
    }
    Result<void> ensureDirectory(std::string_view) override {
        return Result<void>::ok();
    }
    Result<std::string> readFile(std::string_view) const override {
        return Result<std::string>::ok({});
    }
    Result<void> writeTempAndSync(std::string_view, std::string_view) override {
        return Result<void>::ok();
    }
    Result<void> renameFile(std::string_view, std::string_view) override {
        return Result<void>::ok();
    }
    Result<void> copyFile(std::string_view, std::string_view) override {
        return Result<void>::ok();
    }
    Result<void> removeFile(std::string_view) override {
        return Result<void>::ok();
    }
    Result<void> removeDirectoryRecursive(std::string_view) override {
        return Result<void>::ok();
    }
};

struct RecordingTrackObserver final : public IPlaybackServiceObserver {
    std::vector<TrackInfo> lastTracks{};
    std::optional<std::int64_t> lastAudio{};
    std::optional<std::int64_t> lastSub{};
    std::optional<std::int64_t> lastVideo{};
    int trackNotifications{0};

    void onPlaybackStateChanged(PlaybackState) override {}
    void onPlaybackPositionChanged(const PlaybackPosition&) override {}
    void onPlaybackError(const Error&) override {}
    void onPlaybackTracksChanged(const std::vector<TrackInfo>& tracks) override {
        lastTracks = tracks;
        ++trackNotifications;
    }
    void onPlaybackSelectedTracksChanged(std::optional<std::int64_t> audioId,
                                         std::optional<std::int64_t> subId,
                                         std::optional<std::int64_t> videoId) override {
        lastAudio = audioId;
        lastSub = subId;
        lastVideo = videoId;
    }
};

} // namespace

TEST_CASE("TrackInfo displayName sanitizes control characters and caps length safely",
          "[app][tracks]") {
    TrackInfo ctrl{
        .id = 4,
        .kind = TrackKind::Audio,
        .language = "en\x01g",
        .title = "Main\nAudio\tTrack\x7f",
        .codec = "aac",
        .isDefault = true,
    };
    const std::string label = ctrl.displayName();
    REQUIRE(label == "MainAudioTrack (eng, aac) [Default]");

    // Very long UTF-8 title with multi-byte characters at truncation boundary
    std::string longTitle;
    for (int i = 0; i < 60; ++i) {
        longTitle += "\xE6\x97\xA5"; // 3-byte UTF-8 U+65E5
    }
    TrackInfo longTrack{.id = 5, .kind = TrackKind::Subtitle, .title = longTitle};
    const std::string capped = longTrack.displayName();
    REQUIRE(capped.size() <= 128);
    REQUIRE(capped.substr(capped.size() - 3) == "...");
    // Payload before "..." must be a multiple of 3 bytes (never split UTF-8 codepoint)
    REQUIRE((capped.size() - 3) % 3 == 0);
}

TEST_CASE("PlaybackService validates selectTrack against current track list", "[app][tracks]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;

    engine.setScriptedTracks({
        TrackInfo{.id = 1,
                  .kind = TrackKind::Video,
                  .title = "Video",
                  .codec = "h264",
                  .isDefault = true},
        TrackInfo{.id = 2,
                  .kind = TrackKind::Audio,
                  .language = "eng",
                  .title = "English",
                  .isDefault = true},
        TrackInfo{.id = 3, .kind = TrackKind::Audio, .language = "jpn", .title = "Japanese"},
        TrackInfo{.id = 4, .kind = TrackKind::Subtitle, .language = "eng", .title = "Subs"},
    });

    PlaybackService svc(engine, dispatcher, fs, logger);
    RecordingTrackObserver obs;
    svc.addObserver(&obs);

    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/multi.mkv").value()}, {});
    engine.completeLoad();
    dispatcher.pumpAll();

    REQUIRE(svc.tracks().size() == 4);
    REQUIRE(svc.selectTrack(TrackKind::Audio, 3).isOk());
    REQUIRE(svc.selectedTrackId(TrackKind::Audio) == 3);
    REQUIRE(svc.selectTrack(TrackKind::Subtitle, 4).isOk());
    REQUIRE(svc.selectedTrackId(TrackKind::Subtitle) == 4);
    // Turning subtitles off (std::nullopt) succeeds
    REQUIRE(svc.selectTrack(TrackKind::Subtitle, std::nullopt).isOk());
    REQUIRE_FALSE(svc.selectedTrackId(TrackKind::Subtitle).has_value());

    // Unknown id rejected
    const auto unknownRes = svc.selectTrack(TrackKind::Audio, 999);
    REQUIRE(unknownRes.isErr());
    REQUIRE(unknownRes.error().code == ErrorCode::PlaybackTrackNotFound);

    // Wrong kind rejected (id 4 is Subtitle, not Audio)
    const auto wrongKindRes = svc.selectTrack(TrackKind::Audio, 4);
    REQUIRE(wrongKindRes.isErr());
    REQUIRE(wrongKindRes.error().code == ErrorCode::PlaybackTrackNotFound);
    REQUIRE(svc.selectedTrackId(TrackKind::Audio) == 3);
}

TEST_CASE("Default-selection policy applies user language, forced subtitle, container default, and "
          "fallback",
          "[app][tracks]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;

    PlaybackService svc(engine, dispatcher, fs, logger);

    // Tier 1: User preferred language overrides container default
    svc.setPreferredAudioLanguage("jpn");
    svc.setPreferredSubtitleLanguage("spa");
    engine.setScriptedTracks({
        TrackInfo{.id = 10, .kind = TrackKind::Audio, .language = "eng", .isDefault = true},
        TrackInfo{.id = 11, .kind = TrackKind::Audio, .language = "jpn"},
        TrackInfo{.id = 20, .kind = TrackKind::Subtitle, .language = "eng", .isForced = true},
        TrackInfo{.id = 21, .kind = TrackKind::Subtitle, .language = "spa"},
    });
    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/tier1.mkv").value()}, {});
    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.selectedTrackId(TrackKind::Audio) == 11);
    REQUIRE(svc.selectedTrackId(TrackKind::Subtitle) == 21);
    svc.stop({});
    dispatcher.pumpAll();

    // Tier 2: Forced subtitle wins when preferred subtitle language is empty/unmatched
    svc.setPreferredAudioLanguage("");
    svc.setPreferredSubtitleLanguage("");
    engine.setScriptedTracks({
        TrackInfo{.id = 10, .kind = TrackKind::Audio, .language = "eng"},
        TrackInfo{.id = 11, .kind = TrackKind::Audio, .language = "jpn", .isDefault = true},
        TrackInfo{.id = 20, .kind = TrackKind::Subtitle, .language = "eng", .isDefault = true},
        TrackInfo{.id = 21, .kind = TrackKind::Subtitle, .language = "eng", .isForced = true},
    });
    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/tier2.mkv").value()}, {});
    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.selectedTrackId(TrackKind::Audio) == 11);    // Tier 3 container default for audio
    REQUIRE(svc.selectedTrackId(TrackKind::Subtitle) == 21); // Tier 2 forced subtitle
    svc.stop({});
    dispatcher.pumpAll();

    // Tier 3 & 4: Container default subtitle, or Off when neither forced nor default
    engine.setScriptedTracks({
        TrackInfo{.id = 10, .kind = TrackKind::Audio, .language = "eng"},
        TrackInfo{.id = 20, .kind = TrackKind::Subtitle, .language = "eng"},
    });
    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/tier4.mkv").value()}, {});
    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.selectedTrackId(TrackKind::Audio) == 10);                // Tier 4 first audio track
    REQUIRE_FALSE(svc.selectedTrackId(TrackKind::Subtitle).has_value()); // Tier 4 off
}

TEST_CASE("Mid-playback track list change keeps surviving selections and invalidates stale ones",
          "[app][tracks]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;

    engine.setScriptedTracks({
        TrackInfo{.id = 2, .kind = TrackKind::Audio, .language = "eng"},
        TrackInfo{.id = 4, .kind = TrackKind::Subtitle, .language = "eng"},
    });

    PlaybackService svc(engine, dispatcher, fs, logger);
    RecordingTrackObserver obs;
    svc.addObserver(&obs);

    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/stream.mkv").value()}, {});
    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.selectTrack(TrackKind::Audio, 2).isOk());
    REQUIRE(svc.selectTrack(TrackKind::Subtitle, 4).isOk());
    dispatcher.pumpAll();

    // Mid-playback update: audio id 2 survives, subtitle id 4 disappears (replaced by id 5)
    engine.setScriptedTracks({
        TrackInfo{.id = 2, .kind = TrackKind::Audio, .language = "eng"},
        TrackInfo{.id = 5, .kind = TrackKind::Subtitle, .language = "fra"},
    });
    // Trigger TracksChanged mid-playback via MockEngine::completeLoad() or direct event
    svc.onEngineEventForGeneration(
        svc.currentLoadGeneration(),
        aurora::playback::events::TracksChanged{{
            TrackInfo{.id = 2, .kind = TrackKind::Audio, .language = "eng"},
            TrackInfo{.id = 5, .kind = TrackKind::Subtitle, .language = "fra"},
        }});
    dispatcher.pumpAll();

    REQUIRE(svc.selectedTrackId(TrackKind::Audio) == 2);
    REQUIRE_FALSE(svc.selectedTrackId(TrackKind::Subtitle).has_value());
    REQUIRE(obs.lastAudio == 2);
    REQUIRE_FALSE(obs.lastSub.has_value());
    // Stale id 4 must now be rejected
    REQUIRE(svc.selectTrack(TrackKind::Subtitle, 4).isErr());
}

TEST_CASE("Per-item track preference persists only when privacy.recordHistory is enabled",
          "[app][tracks]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;
    FakeSettingsStore store;

    engine.setScriptedTracks({
        TrackInfo{.id = 2, .kind = TrackKind::Audio, .language = "eng", .isDefault = true},
        TrackInfo{.id = 3, .kind = TrackKind::Audio, .language = "jpn"},
    });

    const auto loc = MediaLocator::fromLocalPath("/syn/privacy.mkv").value();
    {
        PlaybackService svc(engine, dispatcher, fs, logger, &store);
        REQUIRE_FALSE(svc.recordHistoryEnabled()); // Off by default
        svc.open(PlaybackOpenRequest{loc}, {});
        engine.completeLoad();
        dispatcher.pumpAll();
        REQUIRE(svc.selectTrack(TrackKind::Audio, 3).isOk());
        svc.stop({});
        dispatcher.pumpAll();
    }

    // With history OFF, reopening must NOT restore id 3 (falls back to default id 2)
    {
        PlaybackService svc(engine, dispatcher, fs, logger, &store);
        svc.open(PlaybackOpenRequest{loc}, {});
        engine.completeLoad();
        dispatcher.pumpAll();
        REQUIRE(svc.selectedTrackId(TrackKind::Audio) == 2);

        // Enable history -> selecting id 3 now persists per-item preference
        svc.setRecordHistoryEnabled(true);
        REQUIRE(svc.selectTrack(TrackKind::Audio, 3).isOk());
        svc.stop({});
        dispatcher.pumpAll();
    }

    // Reopening with history ON restores id 3
    {
        store.set("privacy.recordHistory", SettingValue{true});
        PlaybackService svc(engine, dispatcher, fs, logger, &store);
        REQUIRE(svc.recordHistoryEnabled());
        svc.open(PlaybackOpenRequest{loc}, {});
        engine.completeLoad();
        dispatcher.pumpAll();
        REQUIRE(svc.selectedTrackId(TrackKind::Audio) == 3);
    }
}

TEST_CASE("Track list changing while selectTrack is in flight invalidates stale selection safely",
          "[app][tracks]") {
    class TrackChangeDuringSelectEngine final : public aurora::playback::IPlaybackEngine {
      public:
        explicit TrackChangeDuringSelectEngine(aurora::app::concurrency::IDispatcher* dispatcher)
            : inner_(nullptr, dispatcher) {}

        PlaybackService* service{nullptr};
        bool dropTrackDuringSelect{false};

        PlaybackCapabilities capabilities() const noexcept override {
            return inner_.capabilities();
        }
        Result<void> load(const MediaLocator& l, const aurora::playback::LoadOptions& o) override {
            return inner_.load(l, o);
        }
        Result<void> play() override {
            return inner_.play();
        }
        Result<void> pause() override {
            return inner_.pause();
        }
        Result<void> stop() override {
            return inner_.stop();
        }
        Result<void> seek(const aurora::playback::SeekRequest& r) override {
            return inner_.seek(r);
        }
        Result<void> setVolume(double v) override {
            return inner_.setVolume(v);
        }
        Result<void> setMute(bool m) override {
            return inner_.setMute(m);
        }
        Result<void> setSpeed(double s) override {
            return inner_.setSpeed(s);
        }
        Result<void> selectTrack(TrackKind k, std::optional<std::int64_t> id) override {
            const auto res = inner_.selectTrack(k, id);
            if (dropTrackDuringSelect && service != nullptr) {
                dropTrackDuringSelect = false;
                service->onEngineEventForGeneration(
                    service->currentLoadGeneration(),
                    aurora::playback::events::TracksChanged{{
                        TrackInfo{.id = 2, .kind = TrackKind::Audio, .language = "eng"},
                    }});
            }
            return res;
        }
        Result<void> addExternalSubtitle(const MediaLocator& l) override {
            return inner_.addExternalSubtitle(l);
        }
        Result<void> setAudioDelay(std::chrono::milliseconds d) override {
            return inner_.setAudioDelay(d);
        }
        Result<void> setSubtitleDelay(std::chrono::milliseconds d) override {
            return inner_.setSubtitleDelay(d);
        }
        Result<aurora::playback::PropertyValue> getProperty(std::string_view n) const override {
            return inner_.getProperty(n);
        }
        Result<void> setProperty(std::string_view n,
                                 const aurora::playback::PropertyValue& v) override {
            return inner_.setProperty(n, v);
        }
        aurora::playback::SubscriptionId
        subscribe(aurora::playback::IEngineEventListener* l) override {
            return inner_.subscribe(l);
        }
        void unsubscribe(aurora::playback::SubscriptionId id) override {
            inner_.unsubscribe(id);
        }
        void shutdown() noexcept override {
            inner_.shutdown();
        }
        void setScriptedTracks(std::vector<TrackInfo> t) {
            inner_.setScriptedTracks(std::move(t));
        }
        void completeLoad() {
            inner_.completeLoad();
        }

      private:
        MockEngine inner_;
    };

    ManualDispatcher dispatcher;
    TrackChangeDuringSelectEngine engine(&dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;
    engine.setScriptedTracks({
        TrackInfo{.id = 2, .kind = TrackKind::Audio, .language = "eng"},
        TrackInfo{.id = 3, .kind = TrackKind::Audio, .language = "jpn"},
    });

    PlaybackService svc(engine, dispatcher, fs, logger);
    engine.service = &svc;
    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/inflight.mkv").value()}, {});
    engine.completeLoad();
    dispatcher.pumpAll();

    engine.dropTrackDuringSelect = true;
    const auto res = svc.selectTrack(TrackKind::Audio, 3);
    dispatcher.pumpAll();
    REQUIRE(res.isErr());
    REQUIRE(res.error().code == ErrorCode::PlaybackTrackNotFound);
    REQUIRE(svc.selectedTrackId(TrackKind::Audio) == 2);
}
