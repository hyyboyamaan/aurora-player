#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/app/playback/PlaybackService.hpp"
#include "aurora/app/playback/SubtitleLoader.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "support/MockEngine.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <map>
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
using namespace aurora::tests::playback;

namespace {

class InMemorySubFs final : public IFileSystem {
  public:
    std::map<std::string, std::string> files{};
    std::map<std::string, Error> readErrors{};

    bool exists(std::string_view path) const noexcept override {
        return files.find(std::string(path)) != files.end();
    }
    Result<void> ensureDirectory(std::string_view) override {
        return Result<void>::ok();
    }
    Result<std::string> readFile(std::string_view path) const override {
        const std::string key(path);
        if (const auto errIt = readErrors.find(key); errIt != readErrors.end()) {
            return Result<std::string>::err(errIt->second);
        }
        const auto it = files.find(key);
        if (it == files.end()) {
            return Result<std::string>::err(
                makeError(ErrorCode::FileNotFound, "error.file.not_found"));
        }
        return Result<std::string>::ok(it->second);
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

} // namespace

TEST_CASE("detectSubtitleEncoding handles BOMs, poor decode warning, binary, and empty buffers",
          "[app][ext_subs]") {
    // 1. Empty
    const auto emptyRes = detectSubtitleEncoding("");
    REQUIRE(emptyRes.isEmpty);

    // 2. SRT UTF-8
    const std::string srtUtf8 = "1\n00:00:01,000 --> 00:00:02,000\nHello world!\n";
    const auto utf8Res = detectSubtitleEncoding(srtUtf8);
    REQUIRE(utf8Res.encoding == SubtitleEncoding::Utf8);
    REQUIRE_FALSE(utf8Res.isBinary);
    REQUIRE_FALSE(utf8Res.poorDecodeWarning);

    // 3. SRT UTF-8 with BOM
    const std::string srtUtf8Bom = std::string("\xEF\xBB\xBF") + srtUtf8;
    const auto utf8BomRes = detectSubtitleEncoding(srtUtf8Bom);
    REQUIRE(utf8BomRes.encoding == SubtitleEncoding::Utf8Bom);
    REQUIRE_FALSE(utf8BomRes.poorDecodeWarning);

    // 4. SRT UTF-16 LE with BOM
    const std::string srtUtf16Le = std::string("\xFF\xFE"
                                               "1\0\n\0",
                                               6);
    const auto utf16LeRes = detectSubtitleEncoding(srtUtf16Le);
    REQUIRE(utf16LeRes.encoding == SubtitleEncoding::Utf16LeBom);
    REQUIRE_FALSE(utf16LeRes.isBinary);

    // 5. SRT UTF-16 BE with BOM
    const std::string srtUtf16Be = std::string("\xFE\xFF"
                                               "\0"
                                               "1\0\n",
                                               6);
    const auto utf16BeRes = detectSubtitleEncoding(srtUtf16Be);
    REQUIRE(utf16BeRes.encoding == SubtitleEncoding::Utf16BeBom);
    REQUIRE_FALSE(utf16BeRes.isBinary);

    // 6. ASS & VTT
    const std::string ass = "[Script Info]\nTitle: Test\n[Events]\nDialogue: "
                            "0,0:00:01.00,0:00:02.00,Default,,0,0,0,,Hi\n";
    REQUIRE(detectSubtitleEncoding(ass).encoding == SubtitleEncoding::Utf8);
    const std::string vtt = "WEBVTT\n\n00:00:01.000 --> 00:00:02.000\nHi\n";
    REQUIRE(detectSubtitleEncoding(vtt).encoding == SubtitleEncoding::Utf8);

    // 7. Malformed SRT / high U+FFFD replacement-character ratio -> poorDecodeWarning
    const std::string poorSrt = "1\n\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD";
    const auto poorRes = detectSubtitleEncoding(poorSrt, "windows-1252");
    REQUIRE(poorRes.poorDecodeWarning);
    REQUIRE(poorRes.warningKey == "warning.subtitle.poor_decode");
    REQUIRE(poorRes.encoding == SubtitleEncoding::FallbackCodepage);

    // 8. Binary garbage
    const std::string binary = std::string("\x89PNG\r\n\x1a\n\x00\x00\x00\x0DIHDR", 16);
    const auto binRes = detectSubtitleEncoding(binary);
    REQUIRE(binRes.isBinary);
    REQUIRE(binRes.encoding == SubtitleEncoding::InvalidBinary);
}

TEST_CASE("addExternalSubtitle validates size cap, extension, readability, and preserves selection "
          "on failure",
          "[app][ext_subs]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    InMemorySubFs fs;
    NullLogger logger;

    fs.files["/media/movie.mkv"] = "media";
    fs.files["/subs/empty.srt"] = "";
    fs.files["/subs/binary.srt"] = std::string("\x00\x01\x02\x03binary", 10);
    fs.files["/subs/wrong.txt"] = "1\n00:00:01,000 --> 00:00:02,000\nHello\n";
    fs.files["/subs/unreadable.srt"] = "ok";
    fs.readErrors["/subs/unreadable.srt"] = makeError(ErrorCode::FileReadFailed, "error.file.read");
    fs.files["/subs/at_cap.srt"] = std::string(kMaxExternalSubtitleBytes, 'a');
    fs.files["/subs/over_cap.srt"] = std::string(kMaxExternalSubtitleBytes + 1, 'a');
    fs.files["/subs/valid.vtt"] = "WEBVTT\n\n00:00:01.000 --> 00:00:02.000\nHi\n";

    engine.setScriptedTracks({
        TrackInfo{.id = 2, .kind = TrackKind::Audio, .language = "eng", .isDefault = true},
        TrackInfo{.id = 4, .kind = TrackKind::Subtitle, .language = "eng", .isDefault = true},
    });

    PlaybackService svc(engine, dispatcher, fs, logger);
    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/media/movie.mkv").value()}, {});
    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.selectedTrackId(TrackKind::Subtitle) == 4);

    // All pre-engine validation failures must NOT call engine and must leave sub 4 selected
    for (const char* badPath : {
             "/subs/empty.srt",
             "/subs/binary.srt",
             "/subs/wrong.txt",
             "/subs/missing.srt",
             "/subs/unreadable.srt",
             "/subs/over_cap.srt",
         }) {
        Result<void> res = Result<void>::ok();
        svc.addExternalSubtitle(MediaLocator::fromLocalPath(badPath).value(), true,
                                [&](Result<void> r) { res = r; });
        REQUIRE(res.isErr());
        REQUIRE(engine.addExternalSubtitleCount() == 0);
        REQUIRE(svc.selectedTrackId(TrackKind::Subtitle) == 4);
    }

    // Engine failure also leaves current subtitle selection untouched
    engine.injectAddExternalSubtitleFailure(
        makeError(ErrorCode::PlaybackOpenFailed, "error.sub.fail"));
    Result<void> engFailRes = Result<void>::ok();
    svc.addExternalSubtitle(MediaLocator::fromLocalPath("/subs/valid.vtt").value(), true,
                            [&](Result<void> r) { engFailRes = r; });
    REQUIRE(engFailRes.isErr());
    REQUIRE(engine.addExternalSubtitleCount() == 1);
    REQUIRE(svc.selectedTrackId(TrackKind::Subtitle) == 4);

    // Exactly at 10 MB cap succeeds
    Result<void> atCapRes = Result<void>::err(makeError(ErrorCode::InternalInvalidState, "unset"));
    svc.addExternalSubtitle(MediaLocator::fromLocalPath("/subs/at_cap.srt").value(), true,
                            [&](Result<void> r) { atCapRes = r; });
    dispatcher.pumpAll();
    REQUIRE(atCapRes.isOk());
    REQUIRE(engine.addExternalSubtitleCount() == 2);
    REQUIRE(engine.lastExternalSubtitlePath() == "/subs/at_cap.srt");

    const auto trackList = svc.tracks();
    const auto extIt = std::find_if(trackList.begin(), trackList.end(),
                                    [](const TrackInfo& t) { return t.isExternal; });
    REQUIRE(extIt != trackList.end());
    REQUIRE(extIt->displayName().find("[External]") != std::string::npos);

    // Removing the active external subtitle clears selection and removes track
    REQUIRE(svc.removeExternalSubtitle(extIt->id).isOk());
    dispatcher.pumpAll();
    REQUIRE_FALSE(svc.selectedTrackId(TrackKind::Subtitle).has_value());
    REQUIRE(svc.removeExternalSubtitle(extIt->id).isErr());
}

TEST_CASE("Sibling-file auto-discovery is off by default and obeys policy caps",
          "[app][ext_subs]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    InMemorySubFs fs;
    NullLogger logger;
    PlaybackService svc(engine, dispatcher, fs, logger);

    REQUIRE_FALSE(svc.subtitleAutoDiscoveryEnabled());

    const std::vector<std::string> entries{
        "/movies/Film.mkv",  "/movies/Film.srt", "/movies/Film.en.ass", "/movies/Film_forced.vtt",
        "/movies/Other.srt", "/movies/Film.txt", "/other_dir/Film.srt",
    };

    REQUIRE(
        discoverSiblingSubtitles("/movies/Film.mkv", entries, svc.subtitleAutoDiscoveryEnabled())
            .empty());

    const auto discovered = discoverSiblingSubtitles("/movies/Film.mkv", entries, true, 2);
    REQUIRE(discovered.size() == 2);
    REQUIRE(discovered[0] == "/movies/Film.srt");
    REQUIRE(discovered[1] == "/movies/Film.en.ass");
}

TEST_CASE("In-flight addExternalSubtitle discards stale result on stop or reopen",
          "[app][ext_subs]") {
    class StopDuringSubAddEngine final : public aurora::playback::IPlaybackEngine {
      public:
        explicit StopDuringSubAddEngine(aurora::app::concurrency::IDispatcher* dispatcher)
            : inner_(nullptr, dispatcher) {}

        PlaybackService* service{nullptr};
        bool stopDuringAdd{false};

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
            return inner_.selectTrack(k, id);
        }
        Result<void> addExternalSubtitle(const MediaLocator& l) override {
            const auto res = inner_.addExternalSubtitle(l);
            if (stopDuringAdd && service != nullptr) {
                stopDuringAdd = false;
                service->stop({});
            }
            return res;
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
        void completeLoad() {
            inner_.completeLoad();
        }

      private:
        MockEngine inner_;
    };

    ManualDispatcher dispatcher;
    StopDuringSubAddEngine engine(&dispatcher);
    InMemorySubFs fs;
    fs.files["/media/a.mkv"] = "media";
    fs.files["/subs/a.srt"] = "1\n00:00:01,000 --> 00:00:02,000\nHi\n";
    NullLogger logger;

    PlaybackService svc(engine, dispatcher, fs, logger);
    engine.service = &svc;

    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/media/a.mkv").value()}, {});
    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Playing);

    engine.stopDuringAdd = true;
    Result<void> subRes = Result<void>::ok();
    svc.addExternalSubtitle(MediaLocator::fromLocalPath("/subs/a.srt").value(), true,
                            [&](Result<void> r) { subRes = r; });
    dispatcher.pumpAll();

    REQUIRE(subRes.isErr());
    REQUIRE(subRes.error().userMessageKey == "error.subtitle.stale_load");
    REQUIRE(svc.state() == PlaybackState::Idle);
    REQUIRE(svc.tracks().empty());
}
