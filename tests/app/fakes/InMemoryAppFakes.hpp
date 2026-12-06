#pragma once

#include "aurora/app/IFileOpener.hpp"
#include "aurora/app/IPlaybackService.hpp"
#include "aurora/app/IPlaylistStore.hpp"
#include "aurora/app/IRecentMediaStore.hpp"
#include "aurora/app/ISettingsStore.hpp"
#include "aurora/app/ISystemServices.hpp"
#include "aurora/domain/queue/PlaybackQueue.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace aurora::tests::app {

class FakePlaybackService final : public aurora::app::IPlaybackService {
  public:
    void open(const aurora::app::PlaybackOpenRequest& request, CompletionCallback onDone) override {
        state_ = request.startPaused ? aurora::domain::playback::PlaybackState::Paused
                                     : aurora::domain::playback::PlaybackState::Playing;
        position_ = aurora::domain::playback::PlaybackPosition::create(
            request.startPosition.value_or(std::chrono::milliseconds{0}),
            std::chrono::milliseconds{60000});
        if (onDone) {
            onDone(aurora::domain::errors::Result<void>::ok());
        }
    }

    void play(CompletionCallback onDone) override {
        state_ = aurora::domain::playback::PlaybackState::Playing;
        if (onDone) {
            onDone(aurora::domain::errors::Result<void>::ok());
        }
    }

    void pause(CompletionCallback onDone) override {
        state_ = aurora::domain::playback::PlaybackState::Paused;
        if (onDone) {
            onDone(aurora::domain::errors::Result<void>::ok());
        }
    }

    void stop(CompletionCallback onDone) override {
        state_ = aurora::domain::playback::PlaybackState::Idle;
        position_ = aurora::domain::playback::PlaybackPosition{};
        if (onDone) {
            onDone(aurora::domain::errors::Result<void>::ok());
        }
    }

    void seek(const aurora::app::PlaybackSeekTarget& target, CompletionCallback onDone) override {
        const auto nextPos = target.relative ? (position_.position + target.offset) : target.offset;
        position_ = aurora::domain::playback::PlaybackPosition::create(nextPos, position_.duration);
        if (onDone) {
            onDone(aurora::domain::errors::Result<void>::ok());
        }
    }

    aurora::domain::errors::Result<void> setVolume(double volume01) override {
        volume_ = volume01;
        return aurora::domain::errors::Result<void>::ok();
    }

    aurora::domain::errors::Result<void> setMute(bool muted) override {
        muted_ = muted;
        return aurora::domain::errors::Result<void>::ok();
    }

    aurora::domain::errors::Result<void> setSpeed(double speed) override {
        speed_ = speed;
        return aurora::domain::errors::Result<void>::ok();
    }

    aurora::domain::errors::Result<void> selectTrack(aurora::domain::playback::TrackKind,
                                                     std::optional<std::int64_t>) override {
        return aurora::domain::errors::Result<void>::ok();
    }

    void addExternalSubtitle(const aurora::domain::media::MediaLocator&, bool,
                             CompletionCallback onDone) override {
        if (onDone) {
            onDone(aurora::domain::errors::Result<void>::ok());
        }
    }

    aurora::domain::errors::Result<void> removeExternalSubtitle(std::int64_t) override {
        return aurora::domain::errors::Result<void>::ok();
    }

    aurora::domain::errors::Result<std::uint64_t>
    enqueue(aurora::domain::media::MediaItem item) override {
        return aurora::domain::errors::Result<std::uint64_t>::ok(queue_.add(std::move(item)));
    }

    aurora::domain::errors::Result<void> removeFromQueue(std::size_t index) override {
        return queue_.removeAt(index);
    }

    void next(CompletionCallback onDone) override {
        queue_.next();
        if (onDone) {
            onDone(aurora::domain::errors::Result<void>::ok());
        }
    }

    void previous(CompletionCallback onDone) override {
        queue_.previous();
        if (onDone) {
            onDone(aurora::domain::errors::Result<void>::ok());
        }
    }

    [[nodiscard]] aurora::domain::playback::PlaybackState state() const noexcept override {
        return state_;
    }

    [[nodiscard]] aurora::domain::playback::PlaybackPosition position() const noexcept override {
        return position_;
    }

    [[nodiscard]] aurora::domain::playback::PlaybackCapabilities
    capabilities() const noexcept override {
        return aurora::domain::playback::PlaybackCapabilities::allMvpDesktop();
    }

    [[nodiscard]] std::vector<aurora::domain::playback::TrackInfo> tracks() const override {
        return tracks_;
    }

  private:
    aurora::domain::playback::PlaybackState state_{aurora::domain::playback::PlaybackState::Idle};
    aurora::domain::playback::PlaybackPosition position_{};
    aurora::domain::queue::PlaybackQueue queue_{};
    std::vector<aurora::domain::playback::TrackInfo> tracks_{};
    double volume_{1.0};
    bool muted_{false};
    double speed_{1.0};
};

class FakeRecentMediaStore final : public aurora::app::IRecentMediaStore {
  public:
    aurora::domain::errors::Result<void>
    recordPlayed(const aurora::app::RecentMediaEntry& entry) override {
        remove(entry.item.id());
        entries_.insert(entries_.begin(), entry);
        return aurora::domain::errors::Result<void>::ok();
    }

    aurora::domain::errors::Result<std::vector<aurora::app::RecentMediaEntry>>
    listRecent(std::size_t limit) const override {
        const std::size_t count = std::min(limit, entries_.size());
        return aurora::domain::errors::Result<std::vector<aurora::app::RecentMediaEntry>>::ok(
            std::vector<aurora::app::RecentMediaEntry>(
                entries_.begin(), entries_.begin() + static_cast<std::ptrdiff_t>(count)));
    }

    aurora::domain::errors::Result<void> remove(const std::string& mediaId) override {
        entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
                                      [&mediaId](const auto& e) { return e.item.id() == mediaId; }),
                       entries_.end());
        return aurora::domain::errors::Result<void>::ok();
    }

    aurora::domain::errors::Result<void> clear() override {
        entries_.clear();
        return aurora::domain::errors::Result<void>::ok();
    }

  private:
    std::vector<aurora::app::RecentMediaEntry> entries_;
};

class FakeSettingsStore final : public aurora::app::ISettingsStore {
  public:
    aurora::domain::errors::Result<std::optional<aurora::app::SettingValue>>
    get(std::string_view key) const override {
        const auto it = map_.find(key);
        if (it == map_.end()) {
            return aurora::domain::errors::Result<std::optional<aurora::app::SettingValue>>::ok(
                std::nullopt);
        }
        return aurora::domain::errors::Result<std::optional<aurora::app::SettingValue>>::ok(
            it->second);
    }

    aurora::domain::errors::Result<void> set(std::string_view key,
                                             const aurora::app::SettingValue& value) override {
        map_.insert_or_assign(std::string(key), value);
        return aurora::domain::errors::Result<void>::ok();
    }

    aurora::domain::errors::Result<void> remove(std::string_view key) override {
        const auto it = map_.find(key);
        if (it != map_.end()) {
            map_.erase(it);
        }
        return aurora::domain::errors::Result<void>::ok();
    }

    bool contains(std::string_view key) const override {
        return map_.find(key) != map_.end();
    }

  private:
    std::map<std::string, aurora::app::SettingValue, std::less<>> map_;
};

class FakePlaylistStore final : public aurora::app::IPlaylistStore {
  public:
    aurora::domain::errors::Result<void>
    save(const aurora::domain::playlist::Playlist& playlist) override {
        store_.insert_or_assign(playlist.id, playlist);
        return aurora::domain::errors::Result<void>::ok();
    }

    aurora::domain::errors::Result<aurora::domain::playlist::Playlist>
    load(const std::string& playlistId) const override {
        const auto it = store_.find(playlistId);
        if (it == store_.end()) {
            return aurora::domain::errors::Result<aurora::domain::playlist::Playlist>::err(
                aurora::domain::errors::makeError(aurora::domain::errors::ErrorCode::FileNotFound,
                                                  "error.playlist.not_found"));
        }
        return aurora::domain::errors::Result<aurora::domain::playlist::Playlist>::ok(it->second);
    }

    aurora::domain::errors::Result<std::vector<aurora::app::PlaylistSummary>>
    list() const override {
        std::vector<aurora::app::PlaylistSummary> out;
        for (const auto& [id, pl] : store_) {
            out.push_back(aurora::app::PlaylistSummary{id, pl.name, pl.modifiedAtEpochMs});
        }
        return aurora::domain::errors::Result<std::vector<aurora::app::PlaylistSummary>>::ok(
            std::move(out));
    }

    aurora::domain::errors::Result<void> remove(const std::string& playlistId) override {
        store_.erase(playlistId);
        return aurora::domain::errors::Result<void>::ok();
    }

  private:
    std::map<std::string, aurora::domain::playlist::Playlist> store_;
};

class FakeFileOpener final : public aurora::app::IFileOpener {
  public:
    void setNextResult(
        aurora::domain::errors::Result<std::vector<aurora::domain::media::MediaLocator>> res) {
        nextResult_ = std::move(res);
    }

    void openFiles(aurora::app::FileOpenMode, OpenCallback onDone) override {
        if (onDone) {
            onDone(nextResult_);
        }
    }

  private:
    aurora::domain::errors::Result<std::vector<aurora::domain::media::MediaLocator>> nextResult_{
        aurora::domain::errors::Result<std::vector<aurora::domain::media::MediaLocator>>::ok({})};
};

class FakeAppClock final : public aurora::app::IClock {
  public:
    std::int64_t nowEpochMs() const noexcept override {
        return epochMs_;
    }
    std::int64_t steadyNowMs() const noexcept override {
        return steadyMs_;
    }

    void setEpochMs(std::int64_t ms) noexcept {
        epochMs_ = ms;
    }
    void advance(std::int64_t deltaMs) noexcept {
        epochMs_ += deltaMs;
        steadyMs_ += deltaMs;
    }

  private:
    std::int64_t epochMs_{1700000000000LL};
    std::int64_t steadyMs_{0};
};

class FakeIdGenerator final : public aurora::app::IIdGenerator {
  public:
    std::string nextId() override {
        return "id-" + std::to_string(counter_++);
    }

  private:
    std::uint64_t counter_{1};
};

class FakePlatformInfo final : public aurora::app::IPlatformInfo {
  public:
    std::string_view osName() const noexcept override {
        return "test-os";
    }
    bool isMobile() const noexcept override {
        return false;
    }
    bool supportsSystemMediaKeys() const noexcept override {
        return true;
    }
    bool supportsHardwareDecode() const noexcept override {
        return true;
    }
};

} // namespace aurora::tests::app
