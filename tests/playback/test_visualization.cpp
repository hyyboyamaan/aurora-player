#include "aurora/domain/playback/AudioVisualizer.hpp"

#include <catch2/catch_test_macros.hpp>
#include <vector>

using namespace aurora::domain::playback;

TEST_CASE("Slice 101: AudioVisualizer defaults Off, drops without blocking, and stops when hidden",
          "[playback][visualization]") {
    AudioVisualizer viz;
    REQUIRE_FALSE(viz.isActive());
    REQUIRE(viz.effectiveFps() == 0);

    std::vector<float> pcm(128, 0.5F);
    REQUIRE_FALSE(viz.tryPushPcm(pcm.data(), pcm.size()));
    REQUIRE(viz.computeFrame().empty());

    // Enable low-cost spectrum bars.
    VisualizationConfig cfg;
    cfg.mode = VisualizationMode::SpectrumBars;
    cfg.lowCostMode = true;
    cfg.bandCount = 32;
    viz.setConfig(cfg);
    REQUIRE(viz.isActive());
    REQUIRE(viz.effectiveBandCount() == 16);
    REQUIRE(viz.effectiveFps() == 15);

    REQUIRE(viz.tryPushPcm(pcm.data(), pcm.size()));
    auto frame = viz.computeFrame();
    REQUIRE(frame.size() == 16);

    // Overflow drops frame instead of blocking.
    std::vector<float> huge(AudioVisualizer::kRingCapacity + 10, 0.25F);
    REQUIRE_FALSE(viz.tryPushPcm(huge.data(), huge.size()));
    REQUIRE(viz.droppedFrames() == 1);

    // Reduced motion enforces <= 3 Hz flash rate.
    cfg.reducedMotion = true;
    viz.setConfig(cfg);
    REQUIRE(viz.effectiveFps() <= 3);

    // Hidden / minimized / paused halts processing immediately.
    viz.setPlaybackVisibility(false, false, false);
    REQUIRE_FALSE(viz.isActive());
    REQUIRE(viz.computeFrame().empty());
}
