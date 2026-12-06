#pragma once

#include <chrono>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <utility>

namespace aurora::app::concurrency {

using Task = std::function<void()>;

class IDispatcher {
  public:
    virtual ~IDispatcher() = default;

    virtual void post(Task task) = 0;
    virtual void postDelayed(std::chrono::milliseconds delay, Task task) = 0;
    [[nodiscard]] virtual bool isCurrentThread() const noexcept = 0;
};

/// Serializes tasks in strict FIFO order onto a target IDispatcher, ensuring
/// at most one task executes at a time without blocking callers.
class SerialQueue : public std::enable_shared_from_this<SerialQueue> {
  public:
    explicit SerialQueue(IDispatcher& dispatcher) noexcept
        : state_(std::make_shared<State>(dispatcher)) {}

    void enqueue(Task task) {
        if (!task) {
            return;
        }
        bool shouldSchedule = false;
        {
            std::lock_guard<std::mutex> lock(state_->mutex);
            state_->queue.push_back(std::move(task));
            if (!state_->scheduled) {
                state_->scheduled = true;
                shouldSchedule = true;
            }
        }
        if (shouldSchedule) {
            scheduleNext(state_);
        }
    }

  private:
    struct State {
        explicit State(IDispatcher& d) noexcept : dispatcher(d) {}
        IDispatcher& dispatcher;
        std::mutex mutex{};
        std::deque<Task> queue{};
        bool scheduled{false};
    };

    static void scheduleNext(std::shared_ptr<State> state) {
        state->dispatcher.post([state]() {
            Task next;
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                if (state->queue.empty()) {
                    state->scheduled = false;
                    return;
                }
                next = std::move(state->queue.front());
                state->queue.pop_front();
            }
            if (next) {
                next();
            }
            bool more = false;
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                more = !state->queue.empty();
                if (!more) {
                    state->scheduled = false;
                }
            }
            if (more) {
                scheduleNext(std::move(state));
            }
        });
    }

    std::shared_ptr<State> state_;
};

} // namespace aurora::app::concurrency
