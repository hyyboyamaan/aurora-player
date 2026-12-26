#include "aurora/platform/DesktopMediaSession.hpp"

#include <utility>

namespace aurora::platform {
namespace {

class NullDesktopMediaSessionAdapter final : public IMediaSessionAdapter {
  public:
    bool initialize(CommandCallback /*onCommand*/) override {
        return true;
    }
    void shutdown() override {}
    void publishState(const DesktopMediaState& /*state*/) override {}
    void publishMetadata(const DesktopMediaMetadata& /*metadata*/) override {}
    void clearMetadata() override {}
};

} // namespace

DesktopMediaSessionController::DesktopMediaSessionController(IMediaSessionAdapter& adapter,
                                                             bool exposeMetadata)
    : adapter_(adapter), exposeMetadata_(exposeMetadata) {}

DesktopMediaSessionController::~DesktopMediaSessionController() {
    stop();
}

bool DesktopMediaSessionController::start(IMediaSessionAdapter::CommandCallback onCommand) {
    if (started_) {
        return true;
    }
    started_ = adapter_.initialize(std::move(onCommand));
    return started_;
}

void DesktopMediaSessionController::stop() {
    if (!started_) {
        return;
    }
    adapter_.clearMetadata();
    adapter_.shutdown();
    started_ = false;
    hasPublishedState_ = false;
    hasRawMetadata_ = false;
}

void DesktopMediaSessionController::onPlaybackStateChanged(const DesktopMediaState& state) {
    if (!started_) {
        return;
    }
    // Emit only on meaningful state/capability transitions, never on a hot timer loop.
    if (hasPublishedState_ && state.status == lastState_.status &&
        state.canGoNext == lastState_.canGoNext &&
        state.canGoPrevious == lastState_.canGoPrevious && state.canSeek == lastState_.canSeek) {
        return;
    }
    lastState_ = state;
    hasPublishedState_ = true;
    adapter_.publishState(state);

    if (state.status == MediaPlaybackStatus::Stopped) {
        hasRawMetadata_ = false;
        rawMetadata_ = {};
        adapter_.clearMetadata();
    }
}

void DesktopMediaSessionController::onMetadataChanged(const DesktopMediaMetadata& metadata) {
    rawMetadata_ = metadata;
    hasRawMetadata_ = true;
    if (!started_ || lastState_.status == MediaPlaybackStatus::Stopped) {
        return;
    }
    pushEffectiveMetadata();
}

void DesktopMediaSessionController::onSeekCommitted(std::int64_t positionMs) {
    if (!started_) {
        return;
    }
    lastState_.positionMs = positionMs;
    hasPublishedState_ = true;
    adapter_.publishState(lastState_);
}

void DesktopMediaSessionController::setExposeMetadata(bool expose) {
    if (exposeMetadata_ == expose) {
        return;
    }
    exposeMetadata_ = expose;
    if (started_ && lastState_.status != MediaPlaybackStatus::Stopped && hasRawMetadata_) {
        pushEffectiveMetadata();
    }
}

void DesktopMediaSessionController::pushEffectiveMetadata() {
    if (exposeMetadata_) {
        adapter_.publishMetadata(rawMetadata_);
        return;
    }
    DesktopMediaMetadata redacted;
    redacted.title = "Aurora Player";
    redacted.durationMs = rawMetadata_.durationMs;
    adapter_.publishMetadata(redacted);
}

std::unique_ptr<IMediaSessionAdapter> createDefaultDesktopMediaSessionAdapter() {
    // Platform-native SMTC / MPRIS2 / MPNowPlayingInfoCenter adapters plug in here
    // at desktop composition; default fallback is safe & no-op in headless/CI builds.
    return std::make_unique<NullDesktopMediaSessionAdapter>();
}

} // namespace aurora::platform
