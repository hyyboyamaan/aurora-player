#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/media/MediaItem.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace aurora::domain::queue {

enum class RepeatMode : std::uint8_t {
    Off = 0,
    One = 1,
    All = 2,
};

struct QueueEntry {
    std::uint64_t entryId{0};
    media::MediaItem item;

    bool operator==(const QueueEntry&) const = default;
};

class IQueueObserver {
  public:
    virtual ~IQueueObserver() = default;
    virtual void onQueueChanged() = 0;
    virtual void onCurrentIndexChanged(std::optional<std::size_t> newIndex) = 0;
    virtual void onRepeatModeChanged(RepeatMode mode) = 0;
    virtual void onShuffleChanged(bool enabled) = 0;
};

/// Deterministic, engine-independent playback queue with repeat modes and
/// seeded permutation-view shuffle that preserves played history.
class PlaybackQueue {
  public:
    PlaybackQueue() = default;

    void addObserver(IQueueObserver* observer);
    void removeObserver(IQueueObserver* observer);

    [[nodiscard]] std::size_t size() const noexcept {
        return entries_.size();
    }
    [[nodiscard]] bool empty() const noexcept {
        return entries_.empty();
    }
    [[nodiscard]] const std::vector<QueueEntry>& entries() const noexcept {
        return entries_;
    }
    [[nodiscard]] std::optional<std::size_t> currentIndex() const noexcept {
        return currentIndex_;
    }
    [[nodiscard]] const QueueEntry* currentEntry() const noexcept;
    [[nodiscard]] RepeatMode repeatMode() const noexcept {
        return repeatMode_;
    }
    [[nodiscard]] bool isShuffleEnabled() const noexcept {
        return shuffleEnabled_;
    }

    /// Appends an item and returns its unique entryId.
    std::uint64_t add(media::MediaItem item);

    /// Inserts an item at [0..size()], returning its unique entryId.
    errors::Result<std::uint64_t> insert(std::size_t index, media::MediaItem item);

    /// Removes the entry at `index`, updating currentIndex per documented rules.
    errors::Result<void> removeAt(std::size_t index);

    /// Moves an entry from `fromIndex` to `toIndex`, preserving current entry identity.
    errors::Result<void> move(std::size_t fromIndex, std::size_t toIndex);

    void clear();

    errors::Result<void> setCurrentIndex(std::optional<std::size_t> index);
    void setRepeatMode(RepeatMode mode);
    void setShuffle(bool enabled, std::uint64_t seed = 0x9E3779B97F4A7C15ULL);

    /// Advances to the next entry according to repeatMode and shuffle state.
    /// Returns the new currentIndex, or std::nullopt if playback stops.
    std::optional<std::size_t> next();

    /// Moves to the previous entry (preserving shuffle played history).
    /// Returns the new currentIndex, or std::nullopt if at start boundary.
    std::optional<std::size_t> previous();

    /// Exposes the active shuffle permutation order (queue indices) for inspection/testing.
    [[nodiscard]] const std::vector<std::size_t>& shuffleOrder() const noexcept {
        return shuffleOrder_;
    }

  private:
    void rebuildShuffleOrder(std::uint64_t seed);
    void notifyQueueChanged();
    void notifyCurrentIndexChanged();
    void notifyRepeatModeChanged();
    void notifyShuffleChanged();

    std::vector<QueueEntry> entries_{};
    std::optional<std::size_t> currentIndex_{std::nullopt};
    RepeatMode repeatMode_{RepeatMode::Off};
    bool shuffleEnabled_{false};
    std::uint64_t shuffleSeed_{0x9E3779B97F4A7C15ULL};
    std::vector<std::size_t> shuffleOrder_{};
    std::size_t shuffleCursor_{0};
    std::uint64_t nextEntryId_{1};
    std::vector<IQueueObserver*> observers_{};
};

} // namespace aurora::domain::queue
