#pragma once

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace aurora::domain::perf {

enum class MemoryProfile {
    Desktop,
    LowRamMobile,
};

enum class TrimLevel {
    Moderate,
    Background,
    Critical,
};

struct PlatformMemoryBudgets final {
    std::uint64_t thumbnailCacheBytes{64ULL * 1024ULL * 1024ULL};
    std::uint64_t metadataCacheBytes{16ULL * 1024ULL * 1024ULL};
    std::uint64_t scanQueueMaxItems{10'000ULL};
    std::uint64_t engineDemuxCacheBytes{64ULL * 1024ULL * 1024ULL};
    std::uint64_t logBufferBytes{4ULL * 1024ULL * 1024ULL};
    std::uint64_t uiImageCacheBytes{32ULL * 1024ULL * 1024ULL};
    std::uint64_t eventQueueMaxItems{2'048ULL};

    [[nodiscard]] static PlatformMemoryBudgets defaults(MemoryProfile profile) noexcept;
};

struct CacheBudgetSnapshot final {
    std::string name;
    std::uint64_t budgetBytes{0};
    std::uint64_t currentBytes{0};
    std::uint64_t peakBytes{0};
    std::uint64_t evictions{0};
    std::uint64_t trimEvents{0};
};

class MemoryBudgetManager final {
  public:
    using TrimCallback = std::function<void(std::uint64_t targetMaxBytes)>;

    void registerCache(std::string name, std::uint64_t budgetBytes, TrimCallback onTrim = nullptr);
    void updateUsage(std::string_view name, std::uint64_t currentBytes,
                     std::uint64_t evictionsDelta = 0);
    void onTrimMemory(TrimLevel level);
    [[nodiscard]] std::vector<CacheBudgetSnapshot> snapshots() const;

  private:
    struct Entry final {
        CacheBudgetSnapshot stats;
        TrimCallback onTrim;
    };

    mutable std::mutex mutex_;
    std::vector<Entry> entries_;
};

template <typename Key, typename Value> class BoundedLruByteCache final {
  public:
    explicit BoundedLruByteCache(std::uint64_t maxBytes) noexcept : maxBytes_(maxBytes) {}

    void setMaxBytes(std::uint64_t newMaxBytes) {
        maxBytes_ = newMaxBytes;
        evictToBudget();
    }

    [[nodiscard]] std::uint64_t maxBytes() const noexcept {
        return maxBytes_;
    }
    [[nodiscard]] std::uint64_t currentBytes() const noexcept {
        return currentBytes_;
    }
    [[nodiscard]] std::uint64_t evictionCount() const noexcept {
        return evictionCount_;
    }
    [[nodiscard]] std::size_t size() const noexcept {
        return index_.size();
    }

    void put(const Key& key, Value value, std::uint64_t weightBytes) {
        if (weightBytes > maxBytes_) {
            remove(key);
            return;
        }
        if (const auto it = index_.find(key); it != index_.end()) {
            currentBytes_ -= it->second->weightBytes;
            it->second->value = std::move(value);
            it->second->weightBytes = weightBytes;
            currentBytes_ += weightBytes;
            items_.splice(items_.begin(), items_, it->second);
        } else {
            items_.push_front(Node{key, std::move(value), weightBytes});
            index_.emplace(key, items_.begin());
            currentBytes_ += weightBytes;
        }
        evictToBudget();
        assert(currentBytes_ <= maxBytes_);
    }

    [[nodiscard]] std::optional<Value> get(const Key& key) {
        const auto it = index_.find(key);
        if (it == index_.end()) {
            return std::nullopt;
        }
        items_.splice(items_.begin(), items_, it->second);
        return it->second->value;
    }

    void remove(const Key& key) {
        const auto it = index_.find(key);
        if (it == index_.end()) {
            return;
        }
        currentBytes_ -= it->second->weightBytes;
        items_.erase(it->second);
        index_.erase(it);
    }

  private:
    struct Node final {
        Key key;
        Value value;
        std::uint64_t weightBytes{0};
    };

    void evictToBudget() {
        while (currentBytes_ > maxBytes_ && !items_.empty()) {
            const auto& back = items_.back();
            currentBytes_ -= back.weightBytes;
            index_.erase(back.key);
            items_.pop_back();
            ++evictionCount_;
        }
    }

    std::uint64_t maxBytes_{0};
    std::uint64_t currentBytes_{0};
    std::uint64_t evictionCount_{0};
    std::list<Node> items_;
    std::unordered_map<Key, typename std::list<Node>::iterator> index_;
};

} // namespace aurora::domain::perf
