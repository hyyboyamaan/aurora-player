#include "aurora/domain/perf/MemoryBudgets.hpp"

#include <algorithm>
#include <utility>

namespace aurora::domain::perf {

PlatformMemoryBudgets PlatformMemoryBudgets::defaults(MemoryProfile profile) noexcept {
    if (profile == MemoryProfile::LowRamMobile) {
        return PlatformMemoryBudgets{
            16ULL * 1024ULL * 1024ULL,
            4ULL * 1024ULL * 1024ULL,
            2'000ULL,
            16ULL * 1024ULL * 1024ULL,
            1ULL * 1024ULL * 1024ULL,
            8ULL * 1024ULL * 1024ULL,
            512ULL,
        };
    }
    return PlatformMemoryBudgets{};
}

void MemoryBudgetManager::registerCache(std::string name, std::uint64_t budgetBytes,
                                        TrimCallback onTrim) {
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.push_back(Entry{
        CacheBudgetSnapshot{std::move(name), budgetBytes, 0, 0, 0, 0},
        std::move(onTrim),
    });
}

void MemoryBudgetManager::updateUsage(std::string_view name, std::uint64_t currentBytes,
                                      std::uint64_t evictionsDelta) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& e : entries_) {
        if (e.stats.name == name) {
            e.stats.currentBytes = currentBytes;
            e.stats.peakBytes = std::max(e.stats.peakBytes, currentBytes);
            e.stats.evictions += evictionsDelta;
            assert(e.stats.currentBytes <= e.stats.budgetBytes);
            return;
        }
    }
}

void MemoryBudgetManager::onTrimMemory(TrimLevel level) {
    std::vector<std::pair<TrimCallback, std::uint64_t>> callbacks;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& e : entries_) {
            std::uint64_t target = e.stats.budgetBytes;
            switch (level) {
            case TrimLevel::Moderate:
                target = e.stats.budgetBytes / 2ULL;
                break;
            case TrimLevel::Background:
                target = e.stats.budgetBytes / 4ULL;
                break;
            case TrimLevel::Critical:
                target = 0ULL;
                break;
            }
            ++e.stats.trimEvents;
            if (e.onTrim) {
                callbacks.emplace_back(e.onTrim, target);
            }
        }
    }
    for (const auto& [cb, target] : callbacks) {
        cb(target);
    }
}

std::vector<CacheBudgetSnapshot> MemoryBudgetManager::snapshots() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<CacheBudgetSnapshot> out;
    out.reserve(entries_.size());
    for (const auto& e : entries_) {
        out.push_back(e.stats);
    }
    return out;
}

} // namespace aurora::domain::perf
