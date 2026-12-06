#pragma once

#include <chrono>

namespace aurora::tests::playback {

class ITestClock {
  public:
    virtual ~ITestClock() = default;
    [[nodiscard]] virtual std::chrono::milliseconds nowMs() const noexcept = 0;
};

class FakeClock final : public ITestClock {
  public:
    explicit FakeClock(std::chrono::milliseconds initial = std::chrono::milliseconds{0}) noexcept
        : now_(initial) {}

    [[nodiscard]] std::chrono::milliseconds nowMs() const noexcept override {
        return now_;
    }

    void advance(std::chrono::milliseconds delta) noexcept {
        if (delta.count() > 0) {
            now_ += delta;
        }
    }

    void setNow(std::chrono::milliseconds tp) noexcept {
        now_ = tp;
    }

  private:
    std::chrono::milliseconds now_;
};

} // namespace aurora::tests::playback
