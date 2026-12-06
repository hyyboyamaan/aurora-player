#pragma once

#include "MpvEventMapper.hpp"

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>

namespace aurora::playback::mpv {

enum class RawEventKind : std::uint8_t {
    None = 0,
    Shutdown = 1,
    EndFile = 2,
    Error = 3,
    PropertyTimePos = 4,
    OtherState = 5,
};

struct RawMpvEvent {
    RawEventKind kind{RawEventKind::None};
    std::uint64_t seq{0};
    double timePosSec{0.0};
    std::optional<MpvEventSnapshot> snapshot{};
};

/// Bounded, drop-oldest coalescing queue for high-frequency property-change events
/// (e.g. time-pos), while never dropping critical state-changing events.
class CoalescingEventQueue {
  public:
    static constexpr std::size_t kMaxPropertyEvents = 16;

    void push(const RawMpvEvent& ev);
    [[nodiscard]] std::optional<RawMpvEvent> pop();

    [[nodiscard]] std::size_t criticalSize() const noexcept {
        return critical_.size();
    }
    [[nodiscard]] std::size_t propertySize() const noexcept {
        return propertyQueue_.size();
    }
    [[nodiscard]] std::size_t droppedPropertyCount() const noexcept {
        return droppedProperty_;
    }

  private:
    std::deque<RawMpvEvent> critical_{};
    std::deque<RawMpvEvent> propertyQueue_{};
    std::size_t droppedProperty_{0};
};

/// Dedicated event pump woken via mpv_set_wakeup_callback (signal-only).
/// Bounds work per wakeup and guarantees stop()+join() before handle destruction.
class MpvEventPump final {
  public:
    static constexpr std::size_t kMaxEventsPerWakeup = 64;

    using PollFn = std::function<RawMpvEvent()>;
    using DispatchFn = std::function<void(const RawMpvEvent&)>;

    MpvEventPump(PollFn pollFn, DispatchFn dispatchFn);
    ~MpvEventPump();

    MpvEventPump(const MpvEventPump&) = delete;
    MpvEventPump& operator=(const MpvEventPump&) = delete;

    /// Safe to call from mpv_set_wakeup_callback (foreign thread, signal-only).
    void notifyWakeup() noexcept;

    /// Stops the pump and joins the worker thread. Idempotent.
    void stop() noexcept;

    [[nodiscard]] bool isRunning() const noexcept {
        return running_.load();
    }
    [[nodiscard]] std::size_t droppedPropertyCount() const noexcept;

  private:
    void runLoop();

    PollFn pollFn_;
    DispatchFn dispatchFn_;

    mutable std::mutex mutex_{};
    std::condition_variable cv_{};
    bool wakeupPending_{false};
    bool stopping_{false};
    std::atomic<bool> running_{false};

    CoalescingEventQueue queue_{};
    std::thread worker_{};
};

} // namespace aurora::playback::mpv
