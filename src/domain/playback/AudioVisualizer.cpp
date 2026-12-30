#include "aurora/domain/playback/AudioVisualizer.hpp"

#include <algorithm>
#include <cmath>

namespace aurora::domain::playback {

AudioVisualizer::AudioVisualizer(VisualizationConfig config)
    : config_(config), ring_(kRingCapacity, 0.0F), prevBands_(effectiveBandCount(), 0.0F) {}

void AudioVisualizer::setConfig(const VisualizationConfig& config) {
    config_ = config;
    prevBands_.assign(effectiveBandCount(), 0.0F);
    if (!isActive()) {
        buffered_ = 0;
        readPos_ = 0;
        writePos_ = 0;
    }
}

void AudioVisualizer::setPlaybackVisibility(bool visible, bool minimized, bool paused) noexcept {
    visible_ = visible;
    minimized_ = minimized;
    paused_ = paused;
    if (!isActive()) {
        buffered_ = 0;
        readPos_ = 0;
        writePos_ = 0;
    }
}

bool AudioVisualizer::isActive() const noexcept {
    return config_.mode != VisualizationMode::Off && visible_ && !minimized_ && !paused_;
}

int AudioVisualizer::effectiveFps() const noexcept {
    if (!isActive()) {
        return 0;
    }
    if (config_.reducedMotion) {
        return std::min(config_.targetFps, 3);
    }
    if (config_.lowCostMode) {
        return std::min(config_.targetFps, 15);
    }
    return std::clamp(config_.targetFps, 1, 60);
}

std::size_t AudioVisualizer::effectiveBandCount() const noexcept {
    const std::size_t clamped = std::clamp<std::size_t>(config_.bandCount, 4, 64);
    return config_.lowCostMode ? std::min<std::size_t>(clamped, 16) : clamped;
}

bool AudioVisualizer::tryPushPcm(const float* samples, std::size_t count) noexcept {
    if (!isActive() || samples == nullptr || count == 0) {
        return false;
    }
    if (buffered_ + count > kRingCapacity) {
        droppedFrames_.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    for (std::size_t i = 0; i < count; ++i) {
        ring_[writePos_] = std::clamp(samples[i], -1.0F, 1.0F);
        writePos_ = (writePos_ + 1) % kRingCapacity;
    }
    buffered_ += count;
    return true;
}

std::vector<float> AudioVisualizer::computeFrame() {
    if (!isActive()) {
        return {};
    }
    const std::size_t bands = effectiveBandCount();
    std::vector<float> out(bands, 0.0F);
    if (buffered_ == 0) {
        return out;
    }

    const std::size_t take = std::min<std::size_t>(buffered_, 256);
    const std::size_t perBand = std::max<std::size_t>(1, take / bands);

    for (std::size_t b = 0; b < bands; ++b) {
        float sum = 0.0F;
        std::size_t n = 0;
        for (std::size_t k = 0; k < perBand && buffered_ > 0; ++k) {
            const float s = ring_[readPos_];
            readPos_ = (readPos_ + 1) % kRingCapacity;
            --buffered_;
            sum += (config_.mode == VisualizationMode::Waveform) ? (0.5F + 0.5F * s) : std::abs(s);
            ++n;
        }
        float val = (n > 0) ? (sum / static_cast<float>(n)) : 0.0F;
        if (config_.reducedMotion && b < prevBands_.size()) {
            val = 0.7F * prevBands_[b] + 0.3F * val;
        }
        out[b] = std::clamp(val, 0.0F, 1.0F);
        if (b < prevBands_.size()) {
            prevBands_[b] = out[b];
        }
    }
    return out;
}

} // namespace aurora::domain::playback
