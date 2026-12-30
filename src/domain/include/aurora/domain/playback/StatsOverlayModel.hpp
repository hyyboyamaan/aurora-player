#pragma once

#include "aurora/domain/playback/DecodePathInfo.hpp"

#include <cstdint>
#include <string>

namespace aurora::domain::playback {

struct PlaybackStatsSnapshot {
    std::string videoCodec;
    std::string audioCodec;
    std::int32_t width{0};
    std::int32_t height{0};
    double fps{0.0};
    std::int64_t bitrateKbps{0};
    DecodePathInfo decodePath{};
    std::int64_t decoderDroppedFrames{0};
    std::int64_t voDroppedFrames{0};
    double avSyncOffsetMs{0.0};
    double cacheSeconds{0.0};
    std::string audioDevice{"auto"};
    std::string audioFormat;
};

class StatsOverlayModel {
  public:
    static constexpr std::int64_t kPollIntervalMs = 250; // 4 Hz

    void setVisible(bool visible) noexcept;
    [[nodiscard]] bool isVisible() const noexcept {
        return visible_;
    }
    [[nodiscard]] bool isPollingActive() const noexcept {
        return visible_;
    }

    [[nodiscard]] bool shouldSampleAt(std::int64_t nowMs) const noexcept;
    void updateSnapshot(const PlaybackStatsSnapshot& snapshot, std::int64_t nowMs);
    void resetDroppedBaseline() noexcept;

    [[nodiscard]] const PlaybackStatsSnapshot& snapshot() const noexcept {
        return snapshot_;
    }
    [[nodiscard]] std::int64_t decoderDroppedSinceReset() const noexcept;
    [[nodiscard]] std::int64_t voDroppedSinceReset() const noexcept;

    [[nodiscard]] std::string formatRedactedReport() const;

  private:
    bool visible_{false};
    std::int64_t lastSampleMs_{-1000000};
    PlaybackStatsSnapshot snapshot_{};
    std::int64_t baselineDecoderDropped_{0};
    std::int64_t baselineVoDropped_{0};
};

} // namespace aurora::domain::playback
