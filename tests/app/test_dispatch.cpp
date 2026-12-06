#include "aurora/app/concurrency/IDispatcher.hpp"
#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/app/concurrency/ThreadAffinity.hpp"

#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

using namespace aurora::app::concurrency;
using namespace std::chrono_literals;

TEST_CASE("ManualDispatcher orders immediate and delayed tasks deterministically",
          "[app][dispatch]") {
    ManualDispatcher dispatcher;
    REQUIRE(dispatcher.isCurrentThread());

    std::vector<int> order;
    dispatcher.post([&]() { order.push_back(1); });
    dispatcher.postDelayed(100ms, [&]() { order.push_back(3); });
    dispatcher.postDelayed(50ms, [&]() { order.push_back(2); });

    const std::vector<int> exp1{1};
    const std::vector<int> exp12{1, 2};
    const std::vector<int> exp123{1, 2, 3};

    REQUIRE(dispatcher.pumpAll() == 1);
    REQUIRE(order == exp1);

    REQUIRE(dispatcher.advanceAndPump(50ms) == 1);
    REQUIRE(order == exp12);

    REQUIRE(dispatcher.advanceAndPump(50ms) == 1);
    REQUIRE(order == exp123);
    REQUIRE(dispatcher.pendingCount() == 0);
}

TEST_CASE("SerialQueue delivers cross-thread events in strict FIFO order", "[app][dispatch]") {
    ManualDispatcher dispatcher;
    auto serial = std::make_shared<SerialQueue>(dispatcher);

    std::vector<int> received;
    constexpr int kCount = 40;

    std::thread producer([&]() {
        for (int i = 0; i < kCount; ++i) {
            serial->enqueue([&received, i]() { received.push_back(i); });
        }
    });
    producer.join();

    REQUIRE(dispatcher.pumpAll() == static_cast<std::size_t>(kCount));
    REQUIRE(received.size() == static_cast<std::size_t>(kCount));
    for (int i = 0; i < kCount; ++i) {
        REQUIRE(received[static_cast<std::size_t>(i)] == i);
    }
}

TEST_CASE("ThreadAffinityChecker passes on owning thread and triggers on wrong thread",
          "[app][dispatch]") {
    std::atomic<int> violations{0};
    std::string lastContext;
    ThreadAffinityChecker checker([&](std::string_view ctx) {
        ++violations;
        lastContext = std::string(ctx);
    });

    REQUIRE(checker.isOnOwningThread());
    REQUIRE(checker.check("main.thread"));
    REQUIRE(violations.load() == 0);

    bool workerOk = true;
    std::thread worker([&]() { workerOk = checker.check("worker.illegal_call"); });
    worker.join();

    REQUIRE_FALSE(workerOk);
    REQUIRE(violations.load() == 1);
    REQUIRE(lastContext == "worker.illegal_call");
}
