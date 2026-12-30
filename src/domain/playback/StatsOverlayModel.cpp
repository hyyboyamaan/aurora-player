#include "aurora/domain/playback/StatsOverlayModel.hpp"

#include <algorithm>
#include <cstdio>
#include <sstream>

namespace aurora::domain::playback {

void StatsOverlayModel::setVisible(bool visible) noexcept {
    visible_ = visible;
    if (!visible_) {
        lastSampleMs_ = -1000000;
    }
}

bool StatsOverlayModel::shouldSampleAt(std::int64_t nowMs) const noexcept {
    if (!visible_) {
        return false;
    }
    return (nowMs - lastSampleMs_) >= kPollIntervalMs;
}

void StatsOverlayModel::updateSnapshot(const PlaybackStatsSnapshot& snapshot, std::int64_t nowMs) {
    if (!visible_) {
        return;
    }
    snapshot_ = snapshot;
    lastSampleMs_ = nowMs;
}

void StatsOverlayModel::resetDroppedBaseline() noexcept {
    baselineDecoderDropped_ = snapshot_.decoderDroppedFrames;
    baselineVoDropped_ = snapshot_.voDroppedFrames;
}

std::int64_t StatsOverlayModel::decoderDroppedSinceReset() const noexcept {
    return std::max<std::int64_t>(0, snapshot_.decoderDroppedFrames - baselineDecoderDropped_);
}

std::int64_t StatsOverlayModel::voDroppedSinceReset() const noexcept {
    return std::max<std::int64_t>(0, snapshot_.voDroppedFrames - baselineVoDropped_);
}

std::string StatsOverlayModel::formatRedactedReport() const {
    char fpsBuf[24];
    std::snprintf(fpsBuf, sizeof(fpsBuf), "%.2f", snapshot_.fps);
    char avBuf[24];
    std::snprintf(avBuf, sizeof(avBuf), "%.1f", snapshot_.avSyncOffsetMs);
    char cacheBuf[24];
    std::snprintf(cacheBuf, sizeof(cacheBuf), "%.1f", snapshot_.cacheSeconds);

    std::ostringstream oss;
    oss << "Video: " << snapshot_.videoCodec << " " << snapshot_.width << "x" << snapshot_.height
        << " @ " << fpsBuf << " fps (" << snapshot_.bitrateKbps << " kbps)\n"
        << "Decode: " << HwdecDiagnostics::formatRedactedSummary(snapshot_.decodePath) << "\n"
        << "Dropped: decoder=" << snapshot_.decoderDroppedFrames
        << " (since reset=" << decoderDroppedSinceReset() << "), "
        << "vo=" << snapshot_.voDroppedFrames << " (since reset=" << voDroppedSinceReset() << ")\n"
        << "A/V Sync: " << avBuf << " ms | Cache: " << cacheBuf << " s\n"
        << "Audio: " << snapshot_.audioCodec << " (" << snapshot_.audioFormat << ") via "
        << snapshot_.audioDevice;
    return oss.str();
}

} // namespace aurora::domain::playback
