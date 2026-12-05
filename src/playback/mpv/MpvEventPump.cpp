#include "MpvEventPump.hpp"

#include <utility>

namespace aurora::playback::mpv {

void CoalescingEventQueue::push(const RawMpvEvent& ev) {
    if (ev.kind == RawEventKind::None) {
        return;
    }
    if (ev.kind == RawEventKind::PropertyTimePos) {
        // Coalesce/drop-oldest when bounded capacity is reached
        if (propertyQueue_.size() >= kMaxPropertyEvents) {
            propertyQueue_.pop_front();
            ++droppedProperty_;
        }
        propertyQueue_.push_back(ev);
        return;
    }
    // Never drop state-changing events (Shutdown, EndFile, Error, OtherState)
    critical_.push_back(ev);
}

std::optional<RawMpvEvent> CoalescingEventQueue::pop() {
    if (!critical_.empty()) {
        RawMpvEvent ev = critical_.front();
        critical_.pop_front();
        return ev;
    }
    if (!propertyQueue_.empty()) {
        // Coalesce burst of time-pos updates to the latest sample
        while (propertyQueue_.size() > 1) {
            propertyQueue_.pop_front();
            ++droppedProperty_;
        }
        RawMpvEvent ev = propertyQueue_.front();
        propertyQueue_.pop_front();
        return ev;
    }
    return std::nullopt;
}

MpvEventPump::MpvEventPump(PollFn pollFn, DispatchFn dispatchFn)
    : pollFn_(std::move(pollFn)), dispatchFn_(std::move(dispatchFn)) {
    running_.store(true);
    worker_ = std::thread([this]() { runLoop(); });
}

MpvEventPump::~MpvEventPump() {
    stop();
}

void MpvEventPump::notifyWakeup() noexcept {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        wakeupPending_ = true;
    }
    cv_.notify_one();
}

void MpvEventPump::stop() noexcept {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
    }
    cv_.notify_one();
    if (worker_.joinable()) {
        worker_.join();
    }
    running_.store(false);
}

std::size_t MpvEventPump::droppedPropertyCount() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.droppedPropertyCount();
}

void MpvEventPump::runLoop() {
    while (true) {
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this]() { return stopping_ || wakeupPending_; });
            if (stopping_) {
                break;
            }
            wakeupPending_ = false;
        }

        bool sawShutdown = false;
        std::size_t drained = 0;
        while (drained < kMaxEventsPerWakeup) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (stopping_) {
                    break;
                }
            }
            const RawMpvEvent ev = pollFn_ ? pollFn_() : RawMpvEvent{};
            if (ev.kind == RawEventKind::None) {
                break;
            }
            ++drained;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                queue_.push(ev);
            }
            if (ev.kind == RawEventKind::Shutdown) {
                sawShutdown = true;
                break;
            }
        }

        // If we hit the per-wakeup bound, ensure another pass runs without busy-waiting
        if (drained == kMaxEventsPerWakeup && !sawShutdown) {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!stopping_) {
                wakeupPending_ = true;
            }
        }

        while (true) {
            std::optional<RawMpvEvent> next;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (stopping_) {
                    break;
                }
                next = queue_.pop();
            }
            if (!next.has_value()) {
                break;
            }
            if (dispatchFn_) {
                dispatchFn_(*next);
            }
        }

        if (sawShutdown) {
            std::lock_guard<std::mutex> lock(mutex_);
            stopping_ = true;
            break;
        }
    }
    running_.store(false);
}

} // namespace aurora::playback::mpv
