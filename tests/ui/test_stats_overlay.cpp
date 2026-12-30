#include "aurora/app/playback/ActionRegistry.hpp"
#include "aurora/domain/playback/StatsOverlayModel.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace aurora::domain::playback;
using namespace aurora::app::playback;

TEST_CASE(
    "Slice 107: StatsOverlayModel zero-cost when hidden, 4Hz throttle, dropped counters, report",
    "[ui][stats_overlay]") {
    StatsOverlayModel stats;
    REQUIRE_FALSE(stats.isPollingActive());
    REQUIRE_FALSE(stats.shouldSampleAt(1000));

    PlaybackStatsSnapshot snap;
    snap.videoCodec = "hevc";
    snap.audioCodec = "aac";
    snap.width = 1920;
    snap.height = 1080;
    snap.fps = 23.976;
    snap.bitrateKbps = 4500;
    snap.decodePath = HwdecDiagnostics::fromEngineProbe("d3d11va", "hevc", 1920, 1080);
    snap.decoderDroppedFrames = 5;
    snap.voDroppedFrames = 2;
    snap.avSyncOffsetMs = 1.5;
    snap.cacheSeconds = 4.2;
    snap.audioDevice = "wasapi";
    snap.audioFormat = "floatp 48kHz";

    // Hidden update is ignored.
    stats.updateSnapshot(snap, 1000);
    REQUIRE(stats.snapshot().videoCodec.empty());

    // Show overlay -> polling active, 250ms throttle enforced.
    stats.setVisible(true);
    REQUIRE(stats.isPollingActive());
    REQUIRE(stats.shouldSampleAt(1000));
    stats.updateSnapshot(snap, 1000);
    REQUIRE_FALSE(stats.shouldSampleAt(1100));
    REQUIRE(stats.shouldSampleAt(1250));

    // Dropped counters since start & since reset.
    stats.resetDroppedBaseline();
    snap.decoderDroppedFrames = 8;
    snap.voDroppedFrames = 3;
    stats.updateSnapshot(snap, 1300);
    REQUIRE(stats.decoderDroppedSinceReset() == 3);
    REQUIRE(stats.voDroppedSinceReset() == 1);

    const auto report = stats.formatRedactedReport();
    REQUIRE(report.find("hevc 1920x1080") != std::string::npos);
    REQUIRE(report.find("decoder=8 (since reset=3)") != std::string::npos);
    REQUIRE(report.find("file://") == std::string::npos);

    ActionRegistry reg;
    REQUIRE(reg.primaryShortcut("view.toggle_stats") == "I");
}
