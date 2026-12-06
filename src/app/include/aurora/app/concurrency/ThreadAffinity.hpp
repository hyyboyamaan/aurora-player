#pragma once

#include <cassert>
#include <functional>
#include <string_view>
#include <thread>

namespace aurora::app::concurrency {

/// Debug-only thread-affinity helper for adapters, view models, and stores.
/// Supports an injectable violation callback so unit tests can verify negative
/// affinity checks deterministically without aborting the test process.
class ThreadAffinityChecker {
  public:
    using ViolationHandler = std::function<void(std::string_view)>;

    explicit ThreadAffinityChecker(ViolationHandler onViolation = {}) noexcept
        : owningThread_(std::this_thread::get_id()), onViolation_(std::move(onViolation)) {}

    void rebindToCurrentThread() noexcept {
        owningThread_ = std::this_thread::get_id();
    }

    [[nodiscard]] bool isOnOwningThread() const noexcept {
        return std::this_thread::get_id() == owningThread_;
    }

    /// Returns true if on owning thread; otherwise invokes onViolation (if set)
    /// or triggers debug assert and returns false.
    bool check(std::string_view context) const {
        if (isOnOwningThread()) {
            return true;
        }
        if (onViolation_) {
            onViolation_(context);
            return false;
        }
#ifndef NDEBUG
        assert(false && "ThreadAffinityChecker violation");
#endif
        return false;
    }

  private:
    std::thread::id owningThread_;
    ViolationHandler onViolation_;
};

} // namespace aurora::app::concurrency

#ifndef NDEBUG
#define AURORA_ASSERT_THREAD_AFFINITY(checker, context)                                            \
    do {                                                                                           \
        (void)(checker).check((context));                                                          \
    } while (false)
#else
#define AURORA_ASSERT_THREAD_AFFINITY(checker, context) ((void)0)
#endif
