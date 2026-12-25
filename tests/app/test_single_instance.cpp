#include "aurora/app/SingleInstanceGuard.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

using aurora::app::CliOptions;
using aurora::app::CliTarget;
using aurora::app::ForwardedLaunchRequest;
using aurora::app::ILocalIpcChannel;
using aurora::app::SingleInstanceGuard;
using aurora::app::SingleInstanceOutcome;

namespace {

struct MockIpcBus {
    struct Entry {
        bool locked{false};
        bool stale{false};
        bool hung{false};
        std::function<void(std::string_view)> handler;
    };
    std::unordered_map<std::string, Entry> entries;
};

class MockLocalIpcChannel final : public ILocalIpcChannel {
  public:
    explicit MockLocalIpcChannel(MockIpcBus& bus) : bus_(bus) {}

    bool tryAcquireLock(std::string_view key, bool& outStaleRecovered) override {
        auto& entry = bus_.entries[std::string(key)];
        if (!entry.locked) {
            entry.locked = true;
            ownedKey_ = std::string(key);
            return true;
        }
        if (entry.stale) {
            entry.stale = false;
            outStaleRecovered = true;
            ownedKey_ = std::string(key);
            return true;
        }
        return false;
    }

    bool breakStaleLock(std::string_view key) override {
        auto& entry = bus_.entries[std::string(key)];
        entry.locked = false;
        entry.stale = false;
        entry.hung = false;
        entry.handler = nullptr;
        return true;
    }

    bool startServer(std::string_view key,
                     std::function<void(std::string_view)> onMessage) override {
        bus_.entries[std::string(key)].handler = std::move(onMessage);
        return true;
    }

    void stopServer() override {
        if (!ownedKey_.empty()) {
            bus_.entries[ownedKey_].handler = nullptr;
        }
    }

    void releaseLock() override {
        if (!ownedKey_.empty()) {
            bus_.entries[ownedKey_].locked = false;
            ownedKey_.clear();
        }
    }

    bool sendMessageToPrimary(std::string_view key, std::string_view payload,
                              int /*timeoutMs*/) override {
        auto it = bus_.entries.find(std::string(key));
        if (it == bus_.entries.end() || !it->second.locked || it->second.hung ||
            !it->second.handler) {
            return false;
        }
        it->second.handler(payload);
        return true;
    }

  private:
    MockIpcBus& bus_;
    std::string ownedKey_;
};

} // namespace

TEST_CASE("Slice 080: two launches forward arguments to primary", "[app][single_instance]") {
    MockIpcBus bus;
    std::vector<ForwardedLaunchRequest> received;

    SingleInstanceGuard primary("aurora-test-key", std::make_unique<MockLocalIpcChannel>(bus));
    bool stale1 = false;
    REQUIRE(primary.acquireOrForward(
                CliOptions{},
                [&received](ForwardedLaunchRequest req) { received.push_back(std::move(req)); },
                stale1) == SingleInstanceOutcome::PrimaryAcquired);
    REQUIRE_FALSE(stale1);

    CliOptions secondOpts;
    secondOpts.enqueue = true;
    secondOpts.fullscreen = true;
    secondOpts.startSeconds = 42.5;
    secondOpts.targets.push_back(
        CliTarget{"clip.mkv", "/media/clip.mkv", aurora::app::CliTargetKind::LocalFile, false});

    SingleInstanceGuard secondary("aurora-test-key", std::make_unique<MockLocalIpcChannel>(bus));
    bool stale2 = false;
    REQUIRE(secondary.acquireOrForward(secondOpts, nullptr, stale2) ==
            SingleInstanceOutcome::ForwardedToPrimary);
    REQUIRE(received.size() == 1);
    REQUIRE(received[0].enqueue);
    REQUIRE(received[0].fullscreen);
    REQUIRE(received[0].startSeconds.has_value());
    REQUIRE(*received[0].startSeconds == Catch::Approx(42.5));
    REQUIRE(received[0].targets == std::vector<std::string>{"/media/clip.mkv"});
}

TEST_CASE("Slice 080: --new-instance bypasses single-instance forwarding",
          "[app][single_instance]") {
    MockIpcBus bus;
    SingleInstanceGuard primary("aurora-test-key", std::make_unique<MockLocalIpcChannel>(bus));
    bool stale = false;
    REQUIRE(primary.acquireOrForward(CliOptions{}, nullptr, stale) ==
            SingleInstanceOutcome::PrimaryAcquired);

    CliOptions independentOpts;
    independentOpts.newInstance = true;
    SingleInstanceGuard second("aurora-test-key", std::make_unique<MockLocalIpcChannel>(bus));
    REQUIRE(second.acquireOrForward(independentOpts, nullptr, stale) ==
            SingleInstanceOutcome::IndependentInstance);
}

TEST_CASE("Slice 080: stale lock and hung primary recovery", "[app][single_instance]") {
    MockIpcBus bus;
    bus.entries["aurora-stale"].locked = true;
    bus.entries["aurora-stale"].stale = true;

    SingleInstanceGuard recovered("aurora-stale", std::make_unique<MockLocalIpcChannel>(bus));
    bool stale = false;
    REQUIRE(recovered.acquireOrForward(CliOptions{}, nullptr, stale) ==
            SingleInstanceOutcome::PrimaryAcquired);
    REQUIRE(stale);

    bus.entries["aurora-hung"].locked = true;
    bus.entries["aurora-hung"].hung = true;
    SingleInstanceGuard takeover("aurora-hung", std::make_unique<MockLocalIpcChannel>(bus));
    bool hungRecovered = false;
    REQUIRE(takeover.acquireOrForward(CliOptions{}, nullptr, hungRecovered) ==
            SingleInstanceOutcome::PrimaryAcquired);
    REQUIRE(hungRecovered);
}

TEST_CASE("Slice 080: malformed or oversized forwarded messages are rejected",
          "[app][single_instance]") {
    REQUIRE_FALSE(SingleInstanceGuard::decodeRequest("INVALID_HEADER\n").has_value());
    REQUIRE_FALSE(
        SingleInstanceGuard::decodeRequest("AURORA_IPC_V1\nenqueue=2\nfullscreen=0\npaused=0\n"
                                           "start=\ncount=0\n")
            .has_value());
    REQUIRE_FALSE(
        SingleInstanceGuard::decodeRequest("AURORA_IPC_V1\nenqueue=0\nfullscreen=0\npaused=0\n"
                                           "start=-1\ncount=0\n")
            .has_value());

    const std::string oversized(ForwardedLaunchRequest::kMaxPayloadBytes + 10, 'x');
    REQUIRE_FALSE(SingleInstanceGuard::decodeRequest(oversized).has_value());

    MockIpcBus bus;
    std::vector<ForwardedLaunchRequest> received;
    SingleInstanceGuard primary("aurora-bad-msg", std::make_unique<MockLocalIpcChannel>(bus));
    bool stale = false;
    REQUIRE(primary.acquireOrForward(
                CliOptions{},
                [&received](ForwardedLaunchRequest req) { received.push_back(std::move(req)); },
                stale) == SingleInstanceOutcome::PrimaryAcquired);

    bus.entries["aurora-bad-msg"].handler("MALFORMED_PAYLOAD");
    REQUIRE(received.empty());
}
