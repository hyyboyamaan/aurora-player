#pragma once

// Dependency direction rule: Application interfaces depend ONLY on src/domain/ and
// C++20 stdlib. Never include src/playback/ engine headers, libmpv, or Qt UI headers.

#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/media/MediaItem.hpp"
#include "aurora/domain/media/MediaLocator.hpp"
#include "aurora/domain/playback/AbLoopModel.hpp"
#include "aurora/domain/playback/ChapterInfo.hpp"
#include "aurora/domain/playback/PlaybackCapabilities.hpp"
#include "aurora/domain/playback/PlaybackPosition.hpp"
#include "aurora/domain/playback/PlaybackState.hpp"
#include "aurora/domain/playback/TrackInfo.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace aurora::app {

struct PlaybackOpenRequest {
    domain::media::MediaLocator locator;
    std::optional<std::chrono::milliseconds> startPosition{};
    bool startPaused{false};
};

struct PlaybackSeekTarget {
    bool relative{false};
    bool exact{false};
    std::chrono::milliseconds offset{0};
};

class IPlaybackService {
  public:
    using CompletionCallback = std::function<void(domain::errors::Result<void>)>;

    virtual ~IPlaybackService() = default;

    virtual void open(const PlaybackOpenRequest& request, CompletionCallback onDone) = 0;
    virtual void play(CompletionCallback onDone) = 0;
    virtual void pause(CompletionCallback onDone) = 0;
    virtual void stop(CompletionCallback onDone) = 0;
    virtual void seek(const PlaybackSeekTarget& target, CompletionCallback onDone) = 0;

    virtual domain::errors::Result<void> setVolume(double volume01) = 0;
    virtual domain::errors::Result<void> setMute(bool muted) = 0;
    virtual domain::errors::Result<void> setSpeed(double speed) = 0;

    virtual domain::errors::Result<void> selectTrack(domain::playback::TrackKind kind,
                                                     std::optional<std::int64_t> trackId) = 0;
    virtual domain::errors::Result<void> adjustSubDelay(std::chrono::milliseconds delta) {
        (void)delta;
        return domain::errors::Result<void>::ok();
    }
    virtual domain::errors::Result<void> setSubtitleMarginY(std::int64_t marginPx) {
        (void)marginPx;
        return domain::errors::Result<void>::ok();
    }
    virtual domain::errors::Result<void> setDisplayRefreshRateHz(double hz) {
        (void)hz;
        return domain::errors::Result<void>::ok();
    }
    virtual void addExternalSubtitle(const domain::media::MediaLocator& subtitleLocator,
                                     bool selectNow, CompletionCallback onDone) = 0;
    void addExternalSubtitle(const domain::media::MediaLocator& subtitleLocator,
                             CompletionCallback onDone) {
        addExternalSubtitle(subtitleLocator, true, std::move(onDone));
    }
    virtual domain::errors::Result<void> removeExternalSubtitle(std::int64_t trackId) = 0;

    virtual domain::errors::Result<std::uint64_t> enqueue(domain::media::MediaItem item) = 0;
    virtual domain::errors::Result<void> removeFromQueue(std::size_t index) = 0;
    virtual void next(CompletionCallback onDone) = 0;
    virtual void previous(CompletionCallback onDone) = 0;

    [[nodiscard]] virtual domain::playback::PlaybackState state() const noexcept = 0;
    [[nodiscard]] virtual domain::playback::PlaybackPosition position() const noexcept = 0;
    [[nodiscard]] virtual domain::playback::PlaybackCapabilities capabilities() const noexcept = 0;
    [[nodiscard]] virtual std::vector<domain::playback::TrackInfo> tracks() const = 0;
    [[nodiscard]] virtual std::vector<domain::playback::ChapterInfo> chapters() const {
        return {};
    }
    virtual domain::errors::Result<void> jumpToChapter(std::size_t index) {
        (void)index;
        return domain::errors::Result<void>::ok();
    }
    virtual domain::errors::Result<void> nextChapter() {
        return domain::errors::Result<void>::ok();
    }
    virtual domain::errors::Result<void> previousChapter() {
        return domain::errors::Result<void>::ok();
    }
    virtual domain::errors::Result<void> frameStepForward() {
        return domain::errors::Result<void>::ok();
    }
    virtual domain::errors::Result<void> frameStepBackward() {
        return domain::errors::Result<void>::ok();
    }
    virtual domain::errors::Result<void> setAbLoopA() {
        return domain::errors::Result<void>::ok();
    }
    virtual domain::errors::Result<void> setAbLoopB() {
        return domain::errors::Result<void>::ok();
    }
    virtual domain::errors::Result<void> cycleAbLoop() {
        return domain::errors::Result<void>::ok();
    }
    virtual void clearAbLoop() {}
    [[nodiscard]] virtual domain::playback::AbLoopState abLoopState() const {
        return {};
    }
};

} // namespace aurora::app
