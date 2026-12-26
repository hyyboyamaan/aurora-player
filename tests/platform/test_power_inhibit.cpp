#include "aurora/platform/PowerInhibitor.hpp"

#include <catch2/catch_test_macros.hpp>
#include <memory>
#include <string>

using aurora::platform::IPowerInhibitor;
using aurora::platform::PowerInhibitionController;
using aurora::platform::PowerInhibitPolicy;
using aurora::platform::PowerPlaybackState;

namespace {

class FakePowerInhibitor final : public IPowerInhibitor {
  public:
    bool acquire(const std::string& reason) override {
        ++acquireCalls;
        lastReason = reason;
        if (failAcquire) {
            return false;
        }
        held = true;
        return true;
    }

    void release() noexcept override {
        ++releaseCalls;
        held = false;
    }

    bool failAcquire{false};
    bool held{false};
    int acquireCalls{0};
    int releaseCalls{0};
    std::string lastReason;
};

} // namespace

TEST_CASE("Slice 083: inhibits during active video playback and releases on every exit state",
          "[platform][power_inhibit]") {
    FakePowerInhibitor fake;
    PowerInhibitionController ctrl(fake);

    // Audio-only does not inhibit by default.
    ctrl.updatePlaybackState(PowerPlaybackState::Playing, false);
    REQUIRE_FALSE(ctrl.isInhibited());
    REQUIRE_FALSE(fake.held);

    // Video playing acquires once.
    ctrl.updatePlaybackState(PowerPlaybackState::Playing, true);
    REQUIRE(ctrl.isInhibited());
    REQUIRE(fake.held);
    REQUIRE(fake.acquireCalls == 1);

    // Paused, Stopped, Ended, Error all release.
    for (const auto releaseState : {PowerPlaybackState::Paused, PowerPlaybackState::Stopped,
                                    PowerPlaybackState::Ended, PowerPlaybackState::Error}) {
        ctrl.updatePlaybackState(PowerPlaybackState::Playing, true);
        REQUIRE(fake.held);
        ctrl.updatePlaybackState(releaseState, true);
        REQUIRE_FALSE(ctrl.isInhibited());
        REQUIRE_FALSE(fake.held);
    }
}

TEST_CASE("Slice 083: ref-counting, destructor release, disable policy, and acquire failure",
          "[platform][power_inhibit]") {
    FakePowerInhibitor fake;
    {
        PowerInhibitionController ctrl(fake);
        ctrl.updatePlaybackState(PowerPlaybackState::Playing, true);
        ctrl.acquireManualRef();
        REQUIRE(ctrl.activeRefCount() == 2);
        REQUIRE(fake.held);

        ctrl.updatePlaybackState(PowerPlaybackState::Paused, true);
        REQUIRE(ctrl.activeRefCount() == 1);
        REQUIRE(fake.held); // Still held by manual ref

        ctrl.releaseManualRef();
        REQUIRE(ctrl.activeRefCount() == 0);
        REQUIRE_FALSE(fake.held);

        // Re-acquire before scope exit to verify RAII destructor cleanup.
        ctrl.updatePlaybackState(PowerPlaybackState::Playing, true);
        REQUIRE(fake.held);
    }
    REQUIRE_FALSE(fake.held);

    // Disabled policy never inhibits.
    PowerInhibitionController disabledCtrl(fake, PowerInhibitPolicy{false, false});
    disabledCtrl.updatePlaybackState(PowerPlaybackState::Playing, true);
    REQUIRE_FALSE(disabledCtrl.isInhibited());
    REQUIRE_FALSE(fake.held);

    // Failure to inhibit never blocks or leaves osHeld_ true.
    fake.failAcquire = true;
    PowerInhibitionController failingCtrl(fake);
    failingCtrl.updatePlaybackState(PowerPlaybackState::Playing, true);
    REQUIRE_FALSE(failingCtrl.isInhibited());
    REQUIRE_FALSE(fake.held);
}
