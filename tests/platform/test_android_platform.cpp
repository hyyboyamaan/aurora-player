#include "aurora/platform/AndroidAudioFocus.hpp"
#include "aurora/platform/AndroidLifecycle.hpp"
#include "aurora/platform/AndroidMediaSession.hpp"
#include "aurora/platform/AndroidPipController.hpp"
#include "aurora/platform/AndroidSaf.hpp"
#include "aurora/platform/AndroidSurfaceController.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace aurora::platform;

TEST_CASE("Slice 064: AndroidLifecycleMapper pauses video on background and resumes",
          "[android_lifecycle]") {
    AndroidLifecycleMapper mapper;
    mapper.setOrientationPolicy(OrientationPolicy::VideoLandscapeLock);
    mapper.setBackgroundVideoPolicy(BackgroundVideoPolicy::Pause);
    mapper.setPlayingVideo(true, true);

    const auto pauseAct = mapper.onEvent(AndroidLifecycleEvent::Pause);
    REQUIRE(pauseAct.shouldPausePlayback);
    REQUIRE(!pauseAct.shouldRecreateEngine);
    REQUIRE(pauseAct.lockLandscape);
    REQUIRE(mapper.pausedByLifecycle());

    const auto stopAct = mapper.onEvent(AndroidLifecycleEvent::Stop);
    REQUIRE(stopAct.shouldPersistPosition);

    const auto cfgAct = mapper.onEvent(AndroidLifecycleEvent::ConfigChanged);
    REQUIRE(!cfgAct.shouldRecreateEngine);

    const auto resAct = mapper.onEvent(AndroidLifecycleEvent::Resume);
    REQUIRE(resAct.shouldAutoResumePlayback);
    REQUIRE(!mapper.pausedByLifecycle());
}

TEST_CASE("Slice 065: SafUriValidator handles content URIs, history, timeout, and revocation",
          "[android_saf]") {
    REQUIRE(SafUriValidator::isContentUri("content://com.android.externalstorage.documents/1"));
    REQUIRE(!SafUriValidator::isContentUri("file:///sdcard/movie.mp4"));
    REQUIRE(!SafUriValidator::isContentUri("content://provider/../secret"));

    const auto ok = SafUriValidator::validateAndResolve(
        "content://media/external/video/42", true, true, false,
        SafDocumentMetadata{.uri = "content://media/external/video/42",
                            .displayName = "clip.mp4",
                            .mimeType = "video/mp4",
                            .sizeBytes = 1024,
                            .isCloudBacked = false});
    REQUIRE(ok.status == SafUriStatus::Valid);
    REQUIRE(ok.shouldPersistPermission);
    REQUIRE(!ok.promptRepick);

    const auto noHist = SafUriValidator::validateAndResolve("content://media/external/video/42",
                                                            false, true, false);
    REQUIRE(!noHist.shouldPersistPermission);

    const auto revoked = SafUriValidator::validateAndResolve("content://media/external/video/42",
                                                             true, false, false);
    REQUIRE(revoked.status == SafUriStatus::PermissionRevoked);
    REQUIRE(revoked.promptRepick);

    const auto timeout =
        SafUriValidator::validateAndResolve("content://cloud.provider/doc/9", true, true, true);
    REQUIRE(timeout.status == SafUriStatus::ProviderTimeout);
    REQUIRE(timeout.promptRepick);
}

TEST_CASE("Slice 066: AudioFocusMapper handles loss, transient, duck, noisy, and manual pause",
          "[audio_focus]") {
    AudioFocusMapper focus;
    focus.onUserManualPlay();

    const auto duck = focus.onFocusEvent(AudioFocusEvent::LossTransientCanDuck);
    REQUIRE(duck.duckVolume);
    REQUIRE(duck.volumeMultiplier == Catch::Approx(0.25));
    REQUIRE(focus.isDucked());

    const auto regainDuck = focus.onFocusEvent(AudioFocusEvent::Gain);
    REQUIRE(regainDuck.restoreVolume);
    REQUIRE(regainDuck.volumeMultiplier == Catch::Approx(1.0));
    REQUIRE(!focus.isDucked());

    const auto trans = focus.onFocusEvent(AudioFocusEvent::LossTransient);
    REQUIRE(trans.pausePlayback);
    REQUIRE(focus.pausedByFocus());

    const auto regain = focus.onFocusEvent(AudioFocusEvent::Gain);
    REQUIRE(regain.resumePlayback);

    // Manual pause during interruption prevents auto-resume.
    REQUIRE(focus.onFocusEvent(AudioFocusEvent::LossTransient).pausePlayback);
    focus.onUserManualPause();
    REQUIRE(!focus.onFocusEvent(AudioFocusEvent::Gain).resumePlayback);

    focus.onUserManualPlay();
    REQUIRE(focus.onFocusEvent(AudioFocusEvent::BecomingNoisy).pausePlayback);
}

TEST_CASE("Slice 067: MediaSessionPolicy gates foreground service and lock-screen privacy",
          "[media_session]") {
    MediaSessionMetadata audioPlaying{.title = "Track A",
                                      .artist = "Artist",
                                      .durationMs = 180000,
                                      .isPlaying = true,
                                      .hasVideo = false};
    BackgroundAudioPolicy policy{.continueAudioInBackground = true,
                                 .continueVideoAsAudioOnly = false};

    const auto bgAudio = MediaSessionPolicy::evaluate(audioPlaying, policy, true, 35, false, true);
    REQUIRE(bgAudio.startForegroundService);
    REQUIRE(!bgAudio.stopForegroundService);
    REQUIRE(bgAudio.requestPostNotificationsPermission);
    REQUIRE(bgAudio.holdWakelock);
    REQUIRE(bgAudio.lockScreenTitle == "Aurora Player");

    MediaSessionMetadata paused = audioPlaying;
    paused.isPlaying = false;
    const auto bgPaused = MediaSessionPolicy::evaluate(paused, policy, true, 35, true, false);
    REQUIRE(bgPaused.stopForegroundService);
    REQUIRE(!bgPaused.holdWakelock);

    MediaSessionMetadata videoPlaying = audioPlaying;
    videoPlaying.hasVideo = true;
    const auto bgVideo = MediaSessionPolicy::evaluate(videoPlaying, policy, true, 35, true, false);
    REQUIRE(bgVideo.stopForegroundService);
}

TEST_CASE("Slice 069: AndroidSurfaceController tracks attach/detach cycles and frame rate hint",
          "[android_surface]") {
    AndroidSurfaceController ctrl;
    ctrl.setAndroidApiLevel(35);
    ctrl.setFrameRateMatchingEnabled(true);

    for (int i = 0; i < 10; ++i) {
        const auto d1 = ctrl.onSurfaceCreated(AndroidSurfaceMetrics{
            .widthPx = 1920, .heightPx = 1080, .videoFps = 23.976, .surfaceAvailable = true});
        REQUIRE(d1.attachRenderContext);
        REQUIRE(d1.applyFrameRateHint);
        REQUIRE(d1.requestedFrameRateHz == Catch::Approx(23.976));
        REQUIRE(!d1.hdrActive);
        REQUIRE(ctrl.isContextAttached());

        const auto d2 = ctrl.onSurfaceDestroyed();
        REQUIRE(d2.detachRenderContext);
        REQUIRE(!ctrl.isContextAttached());
    }
    REQUIRE(ctrl.cycleCount() == 10);
}

TEST_CASE(
    "Slice 070: AndroidPipController enters PiP, clamps aspect, and handles dismiss vs expand",
    "[android_pip]") {
    const auto enter = AndroidPipController::evaluateUserLeaveHint(PipRequestState{
        .androidApiLevel = 35,
        .deviceSupportsPip = true,
        .isPlayingVideo = true,
        .autoEnterOnHomeEnabled = true,
        .videoWidth = 3840,
        .videoHeight = 1080,
    });
    REQUIRE(enter.pipAvailable);
    REQUIRE(enter.enterPip);
    REQUIRE(enter.hideChrome);
    REQUIRE(enter.aspectNum <= 2390);

    const auto unsupported = AndroidPipController::evaluateUserLeaveHint(
        PipRequestState{.androidApiLevel = 24, .deviceSupportsPip = false, .isPlayingVideo = true});
    REQUIRE(!unsupported.pipAvailable);
    REQUIRE(!unsupported.enterPip);

    AndroidPipController pip;
    REQUIRE(pip.onPipModeChanged(true, false).hideChrome);
    REQUIRE(pip.isInPip());
    const auto expand = pip.onPipModeChanged(false, false);
    REQUIRE(expand.expandToApp);
    REQUIRE(!expand.stopPlaybackOnDismiss);

    REQUIRE(pip.onPipModeChanged(true, false).hideChrome);
    const auto dismiss = pip.onPipModeChanged(false, true);
    REQUIRE(dismiss.stopPlaybackOnDismiss);
}
