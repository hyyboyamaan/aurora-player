#pragma once

#include "aurora/app/concurrency/IDispatcher.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace aurora::app::concurrency {

/// Deterministic, manual-pump IDispatcher for unit and TSAN cross-thread tests.
/// Uses a virtual clock for postDelayed() with zero real-time sleeps.
class ManualDispatcher final : public IDispatcher {
  public:
    ManualDispatcher() noexcept : owningThread_(std::this_thread::get_id()) {}

    void bindToCurrentThread() noexcept {
        owningThread_ = std::this_thread::get_id();
    }

    void post(Task task) override;
    void postDelayed(std::chrono::milliseconds delay, Task task) override;
    [[nodiscard]] bool isCurrentThread() const noexcept override;

    /// Executes at most one ready task; returns true if a task ran.
    bool pumpOnce();

    /// Executes all currently ready tasks (including tasks posted during pumping).
    std::size_t pumpAll();

    /// Advances virtual time and pumps all due delayed & ready tasks.
    std::size_t advanceAndPump(std::chrono::milliseconds delta);

    [[nodiscard]] std::size_t pendingCount() const;
    [[nodiscard]] std::chrono::milliseconds nowMs() const noexcept {
        return nowMs_;
    }

  private:
    struct DelayedEntry {
        std::chrono::milliseconds dueMs;
        std::uint64_t seq;
        Task task;
    };

    std::thread::id owningThread_;
    mutable std::mutex mutex_{};
    std::deque<Task> ready_{};
    std::vector<DelayedEntry> delayed_{};
    std::chrono::milliseconds nowMs_{0};
    std::uint64_t nextSeq_{1};
};

} // namespace aurora::app::concurrency
