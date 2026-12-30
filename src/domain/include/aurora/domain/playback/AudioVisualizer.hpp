#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace aurora::domain::playback {

enum class VisualizationMode : std::uint8_t {
    Off = 0,
    SpectrumBars = 1,
    Waveform = 2,
};

struct VisualizationConfig {
    VisualizationMode mode{VisualizationMode::Off};
    bool lowCostMode{true};
    bool reducedMotion{false};
    int targetFps{30};
    std::size_t bandCount{16};
};

/// Bounded, non-blocking audio visualization analyzer.
/// Default is Off; drops incoming PCM frames rather than blocking the audio thread,
/// and halts all processing when hidden, minimized, paused, or disabled.
class AudioVisualizer {
  public:
    static constexpr double kMaxPhotosensitiveFlashHz = 3.0;
    static constexpr std::size_t kRingCapacity = 2048;

    explicit AudioVisualizer(VisualizationConfig config = {});

    void setConfig(const VisualizationConfig& config);
    [[nodiscard]] const VisualizationConfig& config() const noexcept {
        return config_;
    }

    void setPlaybackVisibility(bool visible, bool minimized, bool paused) noexcept;
    [[nodiscard]] bool isActive() const noexcept;
    [[nodiscard]] int effectiveFps() const noexcept;
    [[nodiscard]] std::size_t effectiveBandCount() const noexcept;

    /// Non-blocking PCM push from audio tap; drops samples if disabled or buffer full.
    bool tryPushPcm(const float* samples, std::size_t count) noexcept;

    /// Computes next normalized [0.0, 1.0] frame on worker thread; empty when inactive.
    [[nodiscard]] std::vector<float> computeFrame();

    [[nodiscard]] std::size_t droppedFrames() const noexcept {
        return droppedFrames_.load(std::memory_order_relaxed);
    }

  private:
    VisualizationConfig config_;
    bool visible_{true};
    bool minimized_{false};
    bool paused_{false};
    std::vector<float> ring_;
    std::size_t writePos_{0};
    std::size_t readPos_{0};
    std::size_t buffered_{0};
    std::vector<float> prevBands_;
    std::atomic<std::size_t> droppedFrames_{0};
};

} // namespace aurora::domain::playback
