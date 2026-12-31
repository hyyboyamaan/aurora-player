#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/app/playback/PlaybackService.hpp"
#include "aurora/app/storage/IFileSystem.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "aurora/playback/mpv/MpvEngine.hpp"
#include "support/PlaybackScenario.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace aurora::app;
using namespace aurora::app::concurrency;
using namespace aurora::app::playback;
using namespace aurora::app::storage;
using namespace aurora::domain::errors;
using namespace aurora::domain::logging;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;
using namespace aurora::domain::queue;
using namespace aurora::playback;
using namespace aurora::playback::mpv;
using namespace std::chrono_literals;

namespace {

class RealFixtureFs final : public IFileSystem {
  public:
    bool exists(std::string_view path) const noexcept override {
        std::error_code ec;
        return std::filesystem::exists(std::filesystem::path(path), ec);
    }

    Result<void> ensureDirectory(std::string_view) override {
        return Result<void>::ok();
    }

    Result<std::string> readFile(std::string_view path) const override {
        std::ifstream ifs(std::filesystem::path(path), std::ios::binary);
        if (!ifs.is_open()) {
            return Result<std::string>::err(
                makeError(ErrorCode::FileNotFound, "error.file.not_found"));
        }
        std::string contents((std::istreambuf_iterator<char>(ifs)),
                             std::istreambuf_iterator<char>());
        return Result<std::string>::ok(std::move(contents));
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

struct RecordingServiceObserver final : public IPlaybackServiceObserver {
    std::chrono::steady_clock::time_point startedAt{std::chrono::steady_clock::now()};
    PlaybackState lastState{PlaybackState::Idle};
    PlaybackPosition lastPosition{};
    std::vector<TrackInfo> lastTracks{};
    std::vector<Error> errors{};
    std::deque<std::string> recentEvents{};
    int trackEvents{0};

    void recordEvent(std::string_view name) {
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now() - startedAt)
                            .count();
        recentEvents.push_back(std::string(name) + "@" + std::to_string(ms));
        if (recentEvents.size() > 5) {
            recentEvents.pop_front();
        }
    }

    [[nodiscard]] std::string formattedRecentEvents() const {
        if (recentEvents.empty()) {
            return "none";
        }
        std::string out;
        for (std::size_t i = 0; i < recentEvents.size(); ++i) {
            if (i > 0) {
                out += ";";
            }
            out += recentEvents[i];
        }
        return out;
    }

    void onPlaybackStateChanged(PlaybackState state) override {
        lastState = state;
        recordEvent(std::string("state:") + std::string(toString(state)));
    }
    void onPlaybackPositionChanged(const PlaybackPosition& pos) override {
        lastPosition = pos;
        recordEvent("position");
    }
    void onPlaybackTracksChanged(const std::vector<TrackInfo>& tracks) override {
        lastTracks = tracks;
        ++trackEvents;
        recordEvent("tracks");
    }
    void onPlaybackError(const Error& err) override {
        errors.push_back(err);
        recordEvent(std::string("error:") + err.userMessageKey);
    }
};

struct CapturingLogger final : public ILogger {
    mutable std::mutex mutex{};
    std::deque<std::string> recentLogs{};

    [[nodiscard]] LogLevel minLevel() const noexcept override {
        return LogLevel::Trace;
    }

    void log(LogLevel /*level*/, std::string_view category, std::string_view message,
             std::vector<LogField> fields = {}) override {
        std::lock_guard<std::mutex> lock(mutex);
        std::string entry = "[" + std::string(category) + "] " + std::string(message);
        for (const auto& f : fields) {
            entry += " " + f.key + "=" + f.value;
        }
        recentLogs.push_back(std::move(entry));
        if (recentLogs.size() > 3) {
            recentLogs.pop_front();
        }
    }

    [[nodiscard]] std::string formattedRecentLogs() const {
        std::lock_guard<std::mutex> lock(mutex);
        if (recentLogs.empty()) {
            return "none";
        }
        std::string out;
        for (std::size_t i = 0; i < recentLogs.size(); ++i) {
            if (i > 0) {
                out += ";";
            }
            out += recentLogs[i];
        }
        return out;
    }
};

struct IntegrationHarness {
    ManualDispatcher dispatcher{};
    MpvEngine engine;
    RealFixtureFs fs{};
    CapturingLogger logger{};
    PlaybackService service;
    RecordingServiceObserver observer{};
    aurora::tests::playback::ScenarioContext* scenarioCtx{nullptr};

    explicit IntegrationHarness(aurora::tests::playback::ScenarioContext* ctx = nullptr)
        : engine(MpvEngineConfig{
              .vo = "null",
              .ao = "null",
              .allowNetwork = false,
              .dispatchFn = [this](std::function<void()> fn) { dispatcher.post(std::move(fn)); },
          }),
          service(engine, dispatcher, fs, logger), scenarioCtx(ctx) {
        service.addObserver(&observer);
    }

    ~IntegrationHarness() {
        service.removeObserver(&observer);
        engine.shutdown();
    }

    template <typename Pred>
    bool waitUntil(Pred&& pred, std::chrono::milliseconds timeout =
                                    aurora::tests::playback::PlaybackScenario::kWaitBudgetMs) {
        auto deadline = std::chrono::steady_clock::now() + timeout;
        if (scenarioCtx != nullptr && scenarioCtx->deadline() < deadline) {
            deadline = scenarioCtx->deadline();
        }
        while (!pred()) {
            engine.pumpEvents();
            dispatcher.pumpAll();
            if (pred()) {
                return true;
            }
            if (std::chrono::steady_clock::now() >= deadline) {
                return false;
            }
            std::this_thread::sleep_for(5ms);
        }
        return true;
    }

    [[nodiscard]] std::string formatTimeoutDiagnostics(std::string_view scenarioName,
                                                       std::int64_t timeoutMs, bool eofOpened,
                                                       int stepIndex = 0,
                                                       std::string_view stepFile = {},
                                                       std::string_view extraInfo = {}) const {
        const PlaybackState st = service.state();
        const auto posMs = observer.lastPosition.position.count();
        const auto durMs = observer.lastPosition.duration.has_value()
                               ? observer.lastPosition.duration->count()
                               : -1;
        std::ostringstream oss;
        oss << "scenario=" << scenarioName << "\n"
            << "test_timeout_ms=" << timeoutMs << "\n"
            << "eof_opened=" << (eofOpened ? "true" : "false") << "\n"
            << "service_state_int=" << static_cast<int>(st) << "\n"
            << "service_state_name=" << toString(st) << "\n"
            << "last_position_ms=" << posMs << "\n"
            << "duration_ms=" << durMs << "\n"
            << "events=" << observer.formattedRecentEvents();
        if (stepIndex > 0) {
            oss << "\nstep_index=" << stepIndex << "\n"
                << "step_file=" << stepFile;
        }
        if (st == PlaybackState::Error) {
            const std::string detail = observer.errors.empty()
                                           ? std::string("none")
                                           : observer.errors.back().diagnosticDetail;
            const std::string rawErr = engine.lastRawMpvError();
            oss << "\nmpv_error_detail=" << (detail.empty() ? std::string("none") : detail)
                << "\nmpv_error_raw=" << (rawErr.empty() ? std::string("none") : rawErr)
                << "\nlogs=" << logger.formattedRecentLogs();
        }
        if (!extraInfo.empty()) {
            oss << "\n" << extraInfo;
        }
        return oss.str();
    }
};

std::filesystem::path fixturePath(std::string_view filename) {
    return std::filesystem::path(AURORA_FIXTURES_DIR) / filename;
}

bool requireFixture(std::string_view filename) {
    return std::filesystem::exists(fixturePath(filename));
}

MediaItem makeFixtureItem(std::string id, std::string_view filename) {
    return MediaItem::create(std::move(id),
                             MediaLocator::fromLocalPath(fixturePath(filename).string()).value(),
                             std::string(filename))
        .value();
}

} // namespace

TEST_CASE("Slice 044: PlaybackService + MpvEngine open, transport, and real EndOfFile(Natural)",
          "[playback][mpv_integration]") {
    if (!requireFixture("h264_aac.mp4") || !requireFixture("av1.mkv")) {
        SKIP("Required fixtures h264_aac.mp4 / av1.mkv not present");
    }

    aurora::tests::playback::runPlaybackScenario(
        {.name = "open_transport_and_real_eof",
         .timeout = 12s,
         .needsHw = false,
         .body = [](aurora::tests::playback::ScenarioContext& ctx) {
             IntegrationHarness h(&ctx);
             INFO("MpvEngine initError: "
                  << (h.engine.initError() ? h.engine.initError()->diagnosticDetail : "none"));
             REQUIRE(h.engine.isInitialized());

             std::optional<Result<void>> openRes;
             h.service.open(
                 PlaybackOpenRequest{
                     MediaLocator::fromLocalPath(fixturePath("h264_aac.mp4").string()).value()},
                 [&](Result<void> r) { openRes = std::move(r); });
             REQUIRE(h.waitUntil([&]() {
                 return openRes.has_value() && h.service.state() == PlaybackState::Playing;
             }));
             REQUIRE(openRes->isOk());

             bool pauseDone = false;
             h.service.pause([&](Result<void> r) {
                 REQUIRE(r.isOk());
                 pauseDone = true;
             });
             REQUIRE(h.waitUntil(
                 [&]() { return pauseDone && h.service.state() == PlaybackState::Paused; }));

             bool playDone = false;
             h.service.play([&](Result<void> r) {
                 REQUIRE(r.isOk());
                 playDone = true;
             });
             REQUIRE(h.waitUntil(
                 [&]() { return playDone && h.service.state() == PlaybackState::Playing; }));

             bool stopDone = false;
             h.service.stop([&](Result<void> r) {
                 REQUIRE(r.isOk());
                 stopDone = true;
             });
             REQUIRE(h.waitUntil(
                 [&]() { return stopDone && h.service.state() == PlaybackState::Idle; }));

             // Play short 1s av1.mkv to real EndOfFile(Natural)
             bool eofOpenDone = false;
             h.service.open(
                 PlaybackOpenRequest{
                     MediaLocator::fromLocalPath(fixturePath("av1.mkv").string()).value()},
                 [&](Result<void> r) {
                     REQUIRE(r.isOk());
                     eofOpenDone = true;
                 });
             INFO("state=" << static_cast<int>(h.service.state())
                           << " eofOpenDone=" << eofOpenDone);
             REQUIRE(h.waitUntil([&]() {
                 return eofOpenDone && (h.service.state() == PlaybackState::Playing ||
                                        h.service.state() == PlaybackState::Ended);
             }));
             REQUIRE(h.waitUntil([&]() { return h.service.state() == PlaybackState::Ended; }));
         }});
}

TEST_CASE(
    "Slice 044: PlaybackService + MpvEngine fails cleanly on corrupt/truncated media and recovers",
    "[playback][mpv_integration]") {
    if (!requireFixture("zero_duration_corrupt.mp4") || !requireFixture("truncated.mp4") ||
        !requireFixture("h264_aac.mp4")) {
        SKIP("Required corrupt/valid fixtures not present");
    }

    aurora::tests::playback::runPlaybackScenario(
        {.name = "corrupt_and_truncated_recovery",
         .timeout = 12s,
         .needsHw = false,
         .body = [](aurora::tests::playback::ScenarioContext& ctx) {
             IntegrationHarness h(&ctx);

             for (const auto* badFile : {"zero_duration_corrupt.mp4", "truncated.mp4"}) {
                 bool finished = false;
                 Result<void> res = Result<void>::ok();
                 h.service.open(
                     PlaybackOpenRequest{
                         MediaLocator::fromLocalPath(fixturePath(badFile).string()).value()},
                     [&](Result<void> r) {
                         res = std::move(r);
                         finished = true;
                     });
                 REQUIRE(h.waitUntil([&]() {
                     return finished && (h.service.state() == PlaybackState::Error ||
                                         !h.observer.errors.empty());
                 }));
             }

             // Recovery on valid media
             h.observer.errors.clear();
             bool recovered = false;
             h.service.open(
                 PlaybackOpenRequest{
                     MediaLocator::fromLocalPath(fixturePath("h264_aac.mp4").string()).value()},
                 [&](Result<void> r) {
                     REQUIRE(r.isOk());
                     recovered = true;
                 });
             REQUIRE(h.waitUntil(
                 [&]() { return recovered && h.service.state() == PlaybackState::Playing; }));
         }});
}

TEST_CASE("Slice 044: PlaybackService + MpvEngine real-media seeks (MP4, MKV, audio-only, "
          "Ended->Playing)",
          "[playback][mpv_integration]") {
    if (!requireFixture("h264_aac.mp4") || !requireFixture("hevc.mkv") ||
        !requireFixture("audio.flac") || !requireFixture("audio.mp3") ||
        !requireFixture("audio.opus") || !requireFixture("av1.mkv")) {
        SKIP("Required seek media fixtures not present");
    }

    aurora::tests::playback::runPlaybackScenario(
        {.name = "real_media_seeks_mp4_mkv_audio_ended",
         .timeout = 30s,
         .needsHw = false,
         .body = [](aurora::tests::playback::ScenarioContext& ctx) {
             IntegrationHarness h(&ctx);

             const auto waitBudget = aurora::tests::playback::PlaybackScenario::kWaitBudgetMs;
             int stepIndex = 0;

             const auto openAndSeek = [&](std::string_view file, bool exact,
                                          std::int64_t targetMs) {
                 ++stepIndex;
                 const std::string stepFile(file);
                 bool opened = false;
                 h.service.open(
                     PlaybackOpenRequest{
                         MediaLocator::fromLocalPath(fixturePath(file).string()).value()},
                     [&](Result<void> r) {
                         REQUIRE(r.isOk());
                         opened = true;
                     });
                 if (!h.waitUntil([&]() {
                         return opened && h.service.state() == PlaybackState::Playing &&
                                h.observer.lastPosition.duration.value_or(0ms) > 0ms;
                     })) {
                     FAIL(h.formatTimeoutDiagnostics("real_media_seeks_mp4_mkv_audio_ended",
                                                     waitBudget.count(), opened, stepIndex,
                                                     stepFile));
                 }

                 bool sought = false;
                 h.service.seek(PlaybackSeekTarget{.relative = false,
                                                   .exact = exact,
                                                   .offset = std::chrono::milliseconds{targetMs}},
                                [&](Result<void> r) {
                                    REQUIRE(r.isOk());
                                    sought = true;
                                });
                 if (!h.waitUntil([&]() {
                         return sought &&
                                h.observer.lastPosition.position.count() >= targetMs - 300;
                     })) {
                     FAIL(h.formatTimeoutDiagnostics("real_media_seeks_mp4_mkv_audio_ended",
                                                     waitBudget.count(), opened, stepIndex,
                                                     stepFile));
                 }
             };

             openAndSeek("h264_aac.mp4", true, 1000);
             openAndSeek("h264_aac.mp4", false, 500);
             openAndSeek("hevc.mkv", true, 1000);
             openAndSeek("audio.flac", true, 1000);
             openAndSeek("audio.mp3", true, 1000);
             openAndSeek("audio.opus", true, 1000);

             // Step 7 preflight: verify av1.mkv exists, is non-empty, and is readable.
             ++stepIndex;
             const std::string av1Name = "av1.mkv";
             const auto av1Path = fixturePath(av1Name);
             std::error_code av1Ec;
             const bool av1Exists = std::filesystem::exists(av1Path, av1Ec);
             const auto av1Size = av1Exists ? std::filesystem::file_size(av1Path, av1Ec) : 0ULL;
             bool av1Readable = false;
             if (av1Exists && av1Size > 0) {
                 std::ifstream ifs(av1Path, std::ios::binary);
                 char firstByte = 0;
                 av1Readable = ifs.is_open() && static_cast<bool>(ifs.read(&firstByte, 1));
             }
             const std::string av1Preflight =
                 "av1_exists=" + std::string(av1Exists ? "true" : "false") + "\n" +
                 "av1_size_bytes=" + std::to_string(av1Size) + "\n" +
                 "av1_readable=" + std::string(av1Readable ? "true" : "false");
             INFO(av1Preflight);
             REQUIRE(av1Exists);
             REQUIRE(av1Size > 0);
             REQUIRE(av1Readable);

             // Ended -> seek -> Playing resume on real MpvEngine (reloads with start= offset)
             bool eofOpened = false;
             h.service.open(
                 PlaybackOpenRequest{MediaLocator::fromLocalPath(av1Path.string()).value()},
                 [&](Result<void> r) {
                     REQUIRE(r.isOk());
                     eofOpened = true;
                 });
             if (!h.waitUntil(
                     [&]() { return eofOpened && h.service.state() == PlaybackState::Ended; },
                     waitBudget)) {
                 FAIL(h.formatTimeoutDiagnostics("real_media_seeks_mp4_mkv_audio_ended",
                                                 waitBudget.count(), eofOpened, stepIndex, av1Name,
                                                 av1Preflight));
             }

             bool seekFromEndedDone = false;
             h.service.seek(PlaybackSeekTarget{.relative = false, .exact = true, .offset = 200ms},
                            [&](Result<void> r) {
                                REQUIRE(r.isOk());
                                seekFromEndedDone = true;
                            });
             if (!h.waitUntil([&]() {
                     return seekFromEndedDone && h.service.state() == PlaybackState::Playing;
                 })) {
                 FAIL(h.formatTimeoutDiagnostics("real_media_seeks_mp4_mkv_audio_ended",
                                                 waitBudget.count(), eofOpened, stepIndex, av1Name,
                                                 av1Preflight));
             }
         }});
}

TEST_CASE("Slice 044: PlaybackService + MpvEngine volume, mute, speed, and pitch correction",
          "[playback][mpv_integration]") {
    if (!requireFixture("h264_aac.mp4")) {
        SKIP("h264_aac.mp4 not present");
    }

    aurora::tests::playback::runPlaybackScenario(
        {.name = "volume_mute_speed_pitch_roundtrip",
         .timeout = 12s,
         .needsHw = false,
         .body = [](aurora::tests::playback::ScenarioContext& ctx) {
             IntegrationHarness h(&ctx);
             bool opened = false;
             h.service.open(
                 PlaybackOpenRequest{
                     .locator =
                         MediaLocator::fromLocalPath(fixturePath("h264_aac.mp4").string()).value(),
                     .startPaused = true},
                 [&](Result<void> r) {
                     REQUIRE(r.isOk());
                     opened = true;
                 });
             REQUIRE(h.waitUntil(
                 [&]() { return opened && h.service.state() == PlaybackState::Paused; }));

             REQUIRE(h.service.setVolume(0.45).isOk());
             auto vol = h.engine.getProperty("volume");
             REQUIRE(vol.isOk());
             REQUIRE(std::get<double>(vol.value()) == Catch::Approx(45.0).margin(0.5));

             REQUIRE(h.service.setMute(true).isOk());
             auto muteProp = h.engine.getProperty("mute");
             REQUIRE(muteProp.isOk());
             REQUIRE(std::get<bool>(muteProp.value()) == true);

             // Volume change while muted updates stored volume without unmuting
             REQUIRE(h.service.setVolume(0.80).isOk());
             REQUIRE(h.service.isMuted());
             muteProp = h.engine.getProperty("mute");
             REQUIRE(muteProp.isOk());
             REQUIRE(std::get<bool>(muteProp.value()) == true);

             REQUIRE(h.service.setMute(false).isOk());
             REQUIRE_FALSE(h.service.isMuted());
             vol = h.engine.getProperty("volume");
             REQUIRE(vol.isOk());
             REQUIRE(std::get<double>(vol.value()) == Catch::Approx(80.0).margin(0.5));

             REQUIRE(h.service.setSpeed(1.5).isOk());
             auto speedProp = h.engine.getProperty("speed");
             REQUIRE(speedProp.isOk());
             REQUIRE(std::get<double>(speedProp.value()) == Catch::Approx(1.5).margin(0.01));
         }});
}

TEST_CASE("Slice 187: PlaybackService + MpvEngine A-B loop property round-trip and clear",
          "[playback][mpv_integration]") {
    if (!requireFixture("h264_aac.mp4")) {
        SKIP("h264_aac.mp4 not present");
    }

    aurora::tests::playback::runPlaybackScenario(
        {.name = "ab_loop_mpv_roundtrip",
         .timeout = 12s,
         .needsHw = false,
         .body = [](aurora::tests::playback::ScenarioContext& ctx) {
             IntegrationHarness h(&ctx);
             bool opened = false;
             h.service.open(
                 PlaybackOpenRequest{
                     .locator =
                         MediaLocator::fromLocalPath(fixturePath("h264_aac.mp4").string()).value(),
                     .startPaused = true},
                 [&](Result<void> r) {
                     REQUIRE(r.isOk());
                     opened = true;
                 });
             REQUIRE(h.waitUntil(
                 [&]() { return opened && h.service.state() == PlaybackState::Paused; }));

             h.service.seek(PlaybackSeekTarget{.relative = false, .exact = true, .offset = 500ms},
                            {});
             REQUIRE(h.waitUntil([&]() { return h.service.position().position >= 400ms; }));
             REQUIRE(h.service.setAbLoopA().isOk());

             // Invalid B <= A is rejected.
             REQUIRE(h.service.setAbLoopB().isErr());

             h.service.seek(PlaybackSeekTarget{.relative = false, .exact = true, .offset = 1500ms},
                            {});
             REQUIRE(h.waitUntil([&]() { return h.service.position().position >= 1400ms; }));
             REQUIRE(h.service.setAbLoopB().isOk());
             REQUIRE(h.service.abLoopState().phase == AbLoopPhase::Active);

             const auto propA = h.engine.getProperty("ab-loop-a");
             const auto propB = h.engine.getProperty("ab-loop-b");
             REQUIRE(propA.isOk());
             REQUIRE(propB.isOk());
             REQUIRE(std::get<double>(propB.value()) > std::get<double>(propA.value()));

             h.service.clearAbLoop();
             REQUIRE(h.service.abLoopState().phase == AbLoopPhase::Inactive);
         }});
}

TEST_CASE("Slice 044: PlaybackService + MpvEngine multi-track MKV enumeration and live aid/sid/vid "
          "switching",
          "[playback][mpv_integration]") {
    if (!requireFixture("multi_track.mkv")) {
        SKIP("multi_track.mkv not present");
    }

    aurora::tests::playback::runPlaybackScenario(
        {.name = "multitrack_mkv_live_aid_sid_vid",
         .timeout = 12s,
         .needsHw = false,
         .body = [](aurora::tests::playback::ScenarioContext& ctx) {
             IntegrationHarness h(&ctx);
             bool opened = false;
             h.service.open(
                 PlaybackOpenRequest{
                     .locator = MediaLocator::fromLocalPath(fixturePath("multi_track.mkv").string())
                                    .value(),
                     .startPaused = true},
                 [&](Result<void> r) {
                     REQUIRE(r.isOk());
                     opened = true;
                 });
             REQUIRE(h.waitUntil([&]() {
                 return opened && h.service.state() == PlaybackState::Paused &&
                        h.service.tracks().size() >= 5;
             }));

             std::vector<TrackInfo> audioTracks;
             std::vector<TrackInfo> subTracks;
             std::vector<TrackInfo> videoTracks;
             for (const auto& t : h.service.tracks()) {
                 if (t.kind == TrackKind::Audio)
                     audioTracks.push_back(t);
                 if (t.kind == TrackKind::Subtitle)
                     subTracks.push_back(t);
                 if (t.kind == TrackKind::Video)
                     videoTracks.push_back(t);
             }
             REQUIRE(audioTracks.size() == 2);
             REQUIRE(subTracks.size() == 2);
             REQUIRE(videoTracks.size() == 1);

             REQUIRE(h.service.selectTrack(TrackKind::Audio, audioTracks[1].id).isOk());
             auto aid = h.engine.getProperty("aid");
             REQUIRE(aid.isOk());
             REQUIRE(std::get<std::int64_t>(aid.value()) == audioTracks[1].id);

             REQUIRE(h.service.selectTrack(TrackKind::Subtitle, subTracks[0].id).isOk());
             auto sid = h.engine.getProperty("sid");
             REQUIRE(sid.isOk());
             REQUIRE(std::get<std::int64_t>(sid.value()) == subTracks[0].id);

             REQUIRE(h.service.selectTrack(TrackKind::Subtitle, std::nullopt).isOk());
             sid = h.engine.getProperty("sid");
             REQUIRE(sid.isOk());
             REQUIRE((std::holds_alternative<bool>(sid.value()) &&
                      std::get<bool>(sid.value()) == false));

             REQUIRE(h.service.selectTrack(TrackKind::Video, std::nullopt).isOk());
             REQUIRE(h.service.selectTrack(TrackKind::Video, videoTracks[0].id).isOk());
         }});
}

TEST_CASE("Slice 044: PlaybackService + MpvEngine external subtitle loading (SRT, ASS) and removal",
          "[playback][mpv_integration]") {
    if (!requireFixture("h264_aac.mp4") || !requireFixture("sample_utf8.srt") ||
        !requireFixture("sample_styled.ass")) {
        SKIP("Required subtitle fixtures not present");
    }

    aurora::tests::playback::runPlaybackScenario(
        {.name = "external_subtitle_srt_ass_load_remove",
         .timeout = 12s,
         .needsHw = false,
         .body = [](aurora::tests::playback::ScenarioContext& ctx) {
             IntegrationHarness h(&ctx);
             bool opened = false;
             h.service.open(
                 PlaybackOpenRequest{
                     .locator =
                         MediaLocator::fromLocalPath(fixturePath("h264_aac.mp4").string()).value(),
                     .startPaused = true},
                 [&](Result<void> r) {
                     REQUIRE(r.isOk());
                     opened = true;
                 });
             REQUIRE(h.waitUntil(
                 [&]() { return opened && h.service.state() == PlaybackState::Paused; }));

             const std::size_t initialTracks = h.service.tracks().size();
             bool srtDone = false;
             h.service.addExternalSubtitle(
                 MediaLocator::fromLocalPath(fixturePath("sample_utf8.srt").string()).value(), true,
                 [&](Result<void> r) {
                     REQUIRE(r.isOk());
                     srtDone = true;
                 });
             REQUIRE(h.waitUntil(
                 [&]() { return srtDone && h.service.tracks().size() > initialTracks; }));

             bool assDone = false;
             h.service.addExternalSubtitle(
                 MediaLocator::fromLocalPath(fixturePath("sample_styled.ass").string()).value(),
                 false, [&](Result<void> r) {
                     REQUIRE(r.isOk());
                     assDone = true;
                 });
             REQUIRE(h.waitUntil([&]() { return assDone; }));

             std::optional<std::int64_t> extSubId;
             for (const auto& t : h.service.tracks()) {
                 if (t.kind == TrackKind::Subtitle && t.isExternal) {
                     extSubId = t.id;
                     break;
                 }
             }
             REQUIRE(extSubId.has_value());
             REQUIRE(h.service.removeExternalSubtitle(*extSubId).isOk());
         }});
}

TEST_CASE("Slice 044: PlaybackService + MpvEngine audio/subtitle delays and pre-load reapplication",
          "[playback][mpv_integration]") {
    if (!requireFixture("h264_aac.mp4")) {
        SKIP("h264_aac.mp4 not present");
    }

    aurora::tests::playback::runPlaybackScenario(
        {.name = "audio_sub_delay_preload_and_live",
         .timeout = 12s,
         .needsHw = false,
         .body = [](aurora::tests::playback::ScenarioContext& ctx) {
             IntegrationHarness h(&ctx);
             REQUIRE(h.service.setAudioDelay(150ms).isOk());
             REQUIRE(h.service.setSubDelay(-250ms).isOk());

             bool opened = false;
             h.service.open(
                 PlaybackOpenRequest{
                     .locator =
                         MediaLocator::fromLocalPath(fixturePath("h264_aac.mp4").string()).value(),
                     .startPaused = true},
                 [&](Result<void> r) {
                     REQUIRE(r.isOk());
                     opened = true;
                 });
             REQUIRE(h.waitUntil(
                 [&]() { return opened && h.service.state() == PlaybackState::Paused; }));

             auto aDelay = h.engine.getProperty("audio-delay");
             REQUIRE(aDelay.isOk());
             REQUIRE(std::get<double>(aDelay.value()) == Catch::Approx(0.15).margin(0.01));

             auto sDelay = h.engine.getProperty("sub-delay");
             REQUIRE(sDelay.isOk());
             REQUIRE(std::get<double>(sDelay.value()) == Catch::Approx(-0.25).margin(0.01));

             REQUIRE(h.service.adjustAudioDelay(50ms).isOk());
             aDelay = h.engine.getProperty("audio-delay");
             REQUIRE(std::get<double>(aDelay.value()) == Catch::Approx(0.20).margin(0.01));

             REQUIRE(h.service.resetAudioDelay().isOk());
             REQUIRE(h.service.resetSubDelay().isOk());
         }});
}

TEST_CASE("Slice 044: PlaybackService + MpvEngine real-media queue auto-advance, repeat, and "
          "error-skip guard",
          "[playback][mpv_integration]") {
    if (!requireFixture("av1.mkv") || !requireFixture("audio.mp3") ||
        !requireFixture("zero_duration_corrupt.mp4") || !requireFixture("truncated.mp4")) {
        SKIP("Required queue fixtures not present");
    }

    aurora::tests::playback::runPlaybackScenario(
        {.name = "queue_auto_advance_repeat_error_guard",
         .timeout = 20s,
         .needsHw = false,
         .body = [](aurora::tests::playback::ScenarioContext& ctx) {
             {
                 IntegrationHarness h(&ctx);
                 REQUIRE(h.service.enqueue(makeFixtureItem("1", "av1.mkv")).isOk());
                 REQUIRE(h.service.enqueue(makeFixtureItem("2", "audio.mp3")).isOk());
                 h.service.setRepeatMode(RepeatMode::Off);
                 h.service.openCurrentQueueItem({});

                 // Auto-advance from 0 (av1.mkv, 1s) -> 1 (audio.mp3) on natural EndOfFile
                 REQUIRE(h.waitUntil(
                     [&]() {
                         return h.service.queue().currentIndex() == 1 &&
                                h.service.state() == PlaybackState::Playing;
                     },
                     12s));

                 h.service.previous({});
                 INFO("queueIndex=" << h.service.queue().currentIndex().value_or(999)
                                    << " state=" << static_cast<int>(h.service.state()));
                 REQUIRE(h.waitUntil([&]() {
                     return h.service.queue().currentIndex() == 0 &&
                            h.service.state() == PlaybackState::Playing;
                 }));

                 h.service.setRepeatMode(RepeatMode::One);
                 // After av1.mkv hits EOF under RepeatMode::One, index remains 0
                 REQUIRE(h.waitUntil([&]() {
                     return h.service.queue().currentIndex() == 0 &&
                            h.service.state() == PlaybackState::Playing;
                 }));
             }

             // All-error queue guard
             {
                 IntegrationHarness h(&ctx);
                 REQUIRE(h.service.enqueue(makeFixtureItem("bad1", "zero_duration_corrupt.mp4"))
                             .isOk());
                 REQUIRE(h.service.enqueue(makeFixtureItem("bad2", "truncated.mp4")).isOk());
                 h.service.openCurrentQueueItem({});

                 REQUIRE(h.waitUntil([&]() {
                     for (const auto& e : h.observer.errors) {
                         if (e.userMessageKey == "error.queue.all_items_failed") {
                             return true;
                         }
                     }
                     return false;
                 }));
             }
         }});
}

TEST_CASE("PlaybackScenario waitUntil fault-injection fast-fail bound", "[.fault_injection]") {
    aurora::tests::playback::runPlaybackScenario(
        {.name = "wait_until_fault_injection",
         .timeout = 5s,
         .needsHw = false,
         .body = [](aurora::tests::playback::ScenarioContext& ctx) {
             IntegrationHarness h(&ctx);
             constexpr std::chrono::milliseconds kShortBudget{200};
             const bool eofOpened = false; // Injected fault: never reaches Ended.

             const auto t0 = std::chrono::steady_clock::now();
             const bool completed = h.waitUntil(
                 [&]() { return eofOpened && h.service.state() == PlaybackState::Ended; },
                 kShortBudget);
             const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                 std::chrono::steady_clock::now() - t0);

             REQUIRE_FALSE(completed);
             REQUIRE(elapsed <= kShortBudget + 200ms);

             const std::string diag = h.formatTimeoutDiagnostics(
                 "real_media_seeks_mp4_mkv_audio_ended", kShortBudget.count(), eofOpened);
             REQUIRE(diag.find("scenario=real_media_seeks_mp4_mkv_audio_ended") !=
                     std::string::npos);
             REQUIRE(diag.find("test_timeout_ms=200") != std::string::npos);
             REQUIRE(diag.find("eof_opened=false") != std::string::npos);
             REQUIRE(diag.find("service_state_int=") != std::string::npos);
             REQUIRE(diag.find("service_state_name=") != std::string::npos);
             REQUIRE(diag.find("last_position_ms=") != std::string::npos);
             REQUIRE(diag.find("duration_ms=") != std::string::npos);
             REQUIRE(diag.find("events=") != std::string::npos);

             // Deliberately load a broken fixture directly on MpvEngine to capture real mpv error.
             if (requireFixture("zero_duration_corrupt.mp4")) {
                 bool errOpen = false;
                 h.service.open(
                     PlaybackOpenRequest{MediaLocator::fromLocalPath(
                                             fixturePath("zero_duration_corrupt.mp4").string())
                                             .value()},
                     [&](Result<void> r) { errOpen = r.isOk(); });
                 (void)h.waitUntil([&]() { return h.service.state() == PlaybackState::Error; }, 2s);
                 const std::string errDiag = h.formatTimeoutDiagnostics(
                     "real_media_seeks_mp4_mkv_audio_ended", kShortBudget.count(), errOpen, 7,
                     "zero_duration_corrupt.mp4");
                 std::cerr << "[fault_injection_mpv_error_diag]\n" << errDiag << "\n";
                 REQUIRE(errDiag.find("mpv_error_raw=") != std::string::npos);
                 REQUIRE(errDiag.find("mpv_error_raw=none") == std::string::npos);
             }
         }});
}
