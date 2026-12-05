#include "aurora/app/concurrency/ManualDispatcher.hpp"

#include <algorithm>
#include <utility>

namespace aurora::app::concurrency {

void ManualDispatcher::post(Task task) {
    if (!task) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    ready_.push_back(std::move(task));
}

void ManualDispatcher::postDelayed(std::chrono::milliseconds delay, Task task) {
    if (!task) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (delay.count() <= 0) {
        ready_.push_back(std::move(task));
        return;
    }
    delayed_.push_back(DelayedEntry{
        .dueMs = nowMs_ + delay,
        .seq = nextSeq_++,
        .task = std::move(task),
    });
}

bool ManualDispatcher::isCurrentThread() const noexcept {
    return std::this_thread::get_id() == owningThread_;
}

bool ManualDispatcher::pumpOnce() {
    Task task;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (ready_.empty()) {
            return false;
        }
        task = std::move(ready_.front());
        ready_.pop_front();
    }
    if (task) {
        task();
    }
    return true;
}

std::size_t ManualDispatcher::pumpAll() {
    std::size_t executed = 0;
    while (pumpOnce()) {
        ++executed;
    }
    return executed;
}

std::size_t ManualDispatcher::advanceAndPump(std::chrono::milliseconds delta) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (delta.count() > 0) {
            nowMs_ += delta;
        }
        std::vector<DelayedEntry> due;
        auto it = delayed_.begin();
        while (it != delayed_.end()) {
            if (it->dueMs <= nowMs_) {
                due.push_back(std::move(*it));
                it = delayed_.erase(it);
            } else {
                ++it;
            }
        }
        std::sort(due.begin(), due.end(), [](const DelayedEntry& a, const DelayedEntry& b) {
            if (a.dueMs != b.dueMs) {
                return a.dueMs < b.dueMs;
            }
            return a.seq < b.seq;
        });
        for (auto& entry : due) {
            ready_.push_back(std::move(entry.task));
        }
    }
    return pumpAll();
}

std::size_t ManualDispatcher::pendingCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return ready_.size() + delayed_.size();
}

} // namespace aurora::app::concurrency
