#include "aurora/domain/queue/PlaybackQueue.hpp"

#include <algorithm>
#include <numeric>
#include <random>
#include <utility>

namespace aurora::domain::queue {

void PlaybackQueue::addObserver(IQueueObserver* observer) {
    if (observer == nullptr) {
        return;
    }
    if (std::find(observers_.begin(), observers_.end(), observer) == observers_.end()) {
        observers_.push_back(observer);
    }
}

void PlaybackQueue::removeObserver(IQueueObserver* observer) {
    observers_.erase(std::remove(observers_.begin(), observers_.end(), observer), observers_.end());
}

const QueueEntry* PlaybackQueue::currentEntry() const noexcept {
    if (!currentIndex_.has_value() || *currentIndex_ >= entries_.size()) {
        return nullptr;
    }
    return &entries_[*currentIndex_];
}

std::uint64_t PlaybackQueue::add(media::MediaItem item) {
    const auto res = insert(entries_.size(), std::move(item));
    return res.value();
}

errors::Result<std::uint64_t> PlaybackQueue::insert(std::size_t index, media::MediaItem item) {
    if (index > entries_.size()) {
        return errors::Result<std::uint64_t>::err(
            errors::makeError(errors::ErrorCode::ConfigurationInvalid, "error.queue.invalid_index",
                              "queue insert index out of range"));
    }

    const std::uint64_t id = nextEntryId_++;
    entries_.insert(entries_.begin() + static_cast<std::ptrdiff_t>(index),
                    QueueEntry{.entryId = id, .item = std::move(item)});

    if (currentIndex_.has_value() && index <= *currentIndex_) {
        ++(*currentIndex_);
    }

    if (shuffleEnabled_) {
        for (auto& pos : shuffleOrder_) {
            if (pos >= index) {
                ++pos;
            }
        }
        shuffleOrder_.push_back(index);
    }

    notifyQueueChanged();
    return errors::Result<std::uint64_t>::ok(id);
}

errors::Result<void> PlaybackQueue::removeAt(std::size_t index) {
    if (index >= entries_.size()) {
        return errors::Result<void>::err(errors::makeError(errors::ErrorCode::ConfigurationInvalid,
                                                           "error.queue.invalid_index",
                                                           "queue removeAt index out of range"));
    }

    const std::optional<std::size_t> prevCurrent = currentIndex_;
    entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(index));

    if (entries_.empty()) {
        currentIndex_ = std::nullopt;
    } else if (currentIndex_.has_value()) {
        if (index < *currentIndex_) {
            --(*currentIndex_);
        } else if (index == *currentIndex_) {
            if (*currentIndex_ < entries_.size()) {
                // Advance to the next item (now sitting at the same index).
            } else if (repeatMode_ == RepeatMode::All) {
                currentIndex_ = 0;
            } else {
                currentIndex_ = std::nullopt;
            }
        }
    }

    if (shuffleEnabled_) {
        auto it = std::find(shuffleOrder_.begin(), shuffleOrder_.end(), index);
        if (it != shuffleOrder_.end()) {
            const auto erasedPos =
                static_cast<std::size_t>(std::distance(shuffleOrder_.begin(), it));
            shuffleOrder_.erase(it);
            if (erasedPos < shuffleCursor_ && shuffleCursor_ > 0) {
                --shuffleCursor_;
            } else if (shuffleCursor_ >= shuffleOrder_.size() && !shuffleOrder_.empty()) {
                shuffleCursor_ = shuffleOrder_.size() - 1;
            }
        }
        for (auto& pos : shuffleOrder_) {
            if (pos > index) {
                --pos;
            }
        }
        if (entries_.empty()) {
            shuffleOrder_.clear();
            shuffleCursor_ = 0;
        }
    }

    notifyQueueChanged();
    if (currentIndex_ != prevCurrent) {
        notifyCurrentIndexChanged();
    }
    return errors::Result<void>::ok();
}

errors::Result<void> PlaybackQueue::move(std::size_t fromIndex, std::size_t toIndex) {
    if (fromIndex >= entries_.size() || toIndex >= entries_.size()) {
        return errors::Result<void>::err(errors::makeError(errors::ErrorCode::ConfigurationInvalid,
                                                           "error.queue.invalid_index",
                                                           "queue move index out of range"));
    }
    if (fromIndex == toIndex) {
        return errors::Result<void>::ok();
    }

    auto remapIndex = [fromIndex, toIndex](std::size_t idx) -> std::size_t {
        if (idx == fromIndex) {
            return toIndex;
        }
        if (fromIndex < toIndex) {
            if (idx > fromIndex && idx <= toIndex) {
                return idx - 1;
            }
        } else {
            if (idx >= toIndex && idx < fromIndex) {
                return idx + 1;
            }
        }
        return idx;
    };

    QueueEntry moved = std::move(entries_[fromIndex]);
    entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(fromIndex));
    entries_.insert(entries_.begin() + static_cast<std::ptrdiff_t>(toIndex), std::move(moved));

    const auto prevCurrent = currentIndex_;
    if (currentIndex_.has_value()) {
        currentIndex_ = remapIndex(*currentIndex_);
    }
    if (shuffleEnabled_) {
        for (auto& pos : shuffleOrder_) {
            pos = remapIndex(pos);
        }
    }

    notifyQueueChanged();
    if (currentIndex_ != prevCurrent) {
        notifyCurrentIndexChanged();
    }
    return errors::Result<void>::ok();
}

void PlaybackQueue::clear() {
    const bool hadEntries = !entries_.empty();
    const bool hadCurrent = currentIndex_.has_value();
    entries_.clear();
    currentIndex_ = std::nullopt;
    shuffleOrder_.clear();
    shuffleCursor_ = 0;

    if (hadEntries) {
        notifyQueueChanged();
    }
    if (hadCurrent) {
        notifyCurrentIndexChanged();
    }
}

errors::Result<void> PlaybackQueue::setCurrentIndex(std::optional<std::size_t> index) {
    if (index.has_value() && *index >= entries_.size()) {
        return errors::Result<void>::err(errors::makeError(errors::ErrorCode::ConfigurationInvalid,
                                                           "error.queue.invalid_index",
                                                           "currentIndex out of range"));
    }
    if (currentIndex_ == index) {
        return errors::Result<void>::ok();
    }
    currentIndex_ = index;

    if (shuffleEnabled_ && currentIndex_.has_value()) {
        auto it = std::find(shuffleOrder_.begin(), shuffleOrder_.end(), *currentIndex_);
        if (it != shuffleOrder_.end()) {
            shuffleCursor_ = static_cast<std::size_t>(std::distance(shuffleOrder_.begin(), it));
        }
    }

    notifyCurrentIndexChanged();
    return errors::Result<void>::ok();
}

void PlaybackQueue::setRepeatMode(RepeatMode mode) {
    if (repeatMode_ == mode) {
        return;
    }
    repeatMode_ = mode;
    notifyRepeatModeChanged();
}

void PlaybackQueue::setShuffle(bool enabled, std::uint64_t seed) {
    shuffleSeed_ = seed;
    const bool changed = (shuffleEnabled_ != enabled);
    shuffleEnabled_ = enabled;

    if (shuffleEnabled_) {
        rebuildShuffleOrder(shuffleSeed_);
    } else {
        shuffleOrder_.clear();
        shuffleCursor_ = 0;
    }

    if (changed) {
        notifyShuffleChanged();
    }
}

void PlaybackQueue::rebuildShuffleOrder(std::uint64_t seed) {
    shuffleOrder_.resize(entries_.size());
    std::iota(shuffleOrder_.begin(), shuffleOrder_.end(), std::size_t{0});
    shuffleCursor_ = 0;

    if (entries_.size() <= 1) {
        return;
    }

    std::mt19937_64 rng(seed);
    if (currentIndex_.has_value() && *currentIndex_ < entries_.size()) {
        std::swap(shuffleOrder_[0], shuffleOrder_[*currentIndex_]);
        std::shuffle(shuffleOrder_.begin() + 1, shuffleOrder_.end(), rng);
    } else {
        std::shuffle(shuffleOrder_.begin(), shuffleOrder_.end(), rng);
    }
}

std::optional<std::size_t> PlaybackQueue::next() {
    if (entries_.empty()) {
        currentIndex_ = std::nullopt;
        return std::nullopt;
    }

    if (repeatMode_ == RepeatMode::One) {
        if (!currentIndex_.has_value()) {
            currentIndex_ = shuffleEnabled_ ? shuffleOrder_[0] : 0;
            notifyCurrentIndexChanged();
        }
        return currentIndex_;
    }

    if (shuffleEnabled_) {
        if (!currentIndex_.has_value()) {
            shuffleCursor_ = 0;
            currentIndex_ = shuffleOrder_[0];
            notifyCurrentIndexChanged();
            return currentIndex_;
        }
        if (shuffleCursor_ + 1 < shuffleOrder_.size()) {
            ++shuffleCursor_;
            currentIndex_ = shuffleOrder_[shuffleCursor_];
            notifyCurrentIndexChanged();
            return currentIndex_;
        }
        if (repeatMode_ == RepeatMode::All) {
            shuffleCursor_ = 0;
            currentIndex_ = shuffleOrder_[0];
            notifyCurrentIndexChanged();
            return currentIndex_;
        }
        currentIndex_ = std::nullopt;
        notifyCurrentIndexChanged();
        return std::nullopt;
    }

    if (!currentIndex_.has_value()) {
        currentIndex_ = 0;
        notifyCurrentIndexChanged();
        return currentIndex_;
    }

    if (*currentIndex_ + 1 < entries_.size()) {
        ++(*currentIndex_);
        notifyCurrentIndexChanged();
        return currentIndex_;
    }

    if (repeatMode_ == RepeatMode::All) {
        currentIndex_ = 0;
        notifyCurrentIndexChanged();
        return currentIndex_;
    }

    currentIndex_ = std::nullopt;
    notifyCurrentIndexChanged();
    return std::nullopt;
}

std::optional<std::size_t> PlaybackQueue::previous() {
    if (entries_.empty()) {
        currentIndex_ = std::nullopt;
        return std::nullopt;
    }

    if (repeatMode_ == RepeatMode::One) {
        if (!currentIndex_.has_value()) {
            currentIndex_ = shuffleEnabled_ ? shuffleOrder_[0] : 0;
            notifyCurrentIndexChanged();
        }
        return currentIndex_;
    }

    if (shuffleEnabled_) {
        if (!currentIndex_.has_value()) {
            shuffleCursor_ = 0;
            currentIndex_ = shuffleOrder_[0];
            notifyCurrentIndexChanged();
            return currentIndex_;
        }
        if (shuffleCursor_ > 0) {
            --shuffleCursor_;
            currentIndex_ = shuffleOrder_[shuffleCursor_];
            notifyCurrentIndexChanged();
            return currentIndex_;
        }
        if (repeatMode_ == RepeatMode::All) {
            shuffleCursor_ = shuffleOrder_.size() - 1;
            currentIndex_ = shuffleOrder_[shuffleCursor_];
            notifyCurrentIndexChanged();
            return currentIndex_;
        }
        currentIndex_ = std::nullopt;
        notifyCurrentIndexChanged();
        return std::nullopt;
    }

    if (!currentIndex_.has_value()) {
        currentIndex_ = entries_.size() - 1;
        notifyCurrentIndexChanged();
        return currentIndex_;
    }

    if (*currentIndex_ > 0) {
        --(*currentIndex_);
        notifyCurrentIndexChanged();
        return currentIndex_;
    }

    if (repeatMode_ == RepeatMode::All) {
        currentIndex_ = entries_.size() - 1;
        notifyCurrentIndexChanged();
        return currentIndex_;
    }

    currentIndex_ = std::nullopt;
    notifyCurrentIndexChanged();
    return std::nullopt;
}

void PlaybackQueue::notifyQueueChanged() {
    for (auto* obs : observers_) {
        obs->onQueueChanged();
    }
}

void PlaybackQueue::notifyCurrentIndexChanged() {
    for (auto* obs : observers_) {
        obs->onCurrentIndexChanged(currentIndex_);
    }
}

void PlaybackQueue::notifyRepeatModeChanged() {
    for (auto* obs : observers_) {
        obs->onRepeatModeChanged(repeatMode_);
    }
}

void PlaybackQueue::notifyShuffleChanged() {
    for (auto* obs : observers_) {
        obs->onShuffleChanged(shuffleEnabled_);
    }
}

} // namespace aurora::domain::queue
