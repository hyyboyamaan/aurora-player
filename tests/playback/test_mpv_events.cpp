#include "MpvEventPump.hpp"

#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

using namespace aurora::playback::mpv;

TEST_CASE("CoalescingEventQueue bounds time-pos flood and never drops state-changing events",
          "[playback][mpv_events]") {
    CoalescingEventQueue queue;

    for (std::uint64_t i = 0; i < 5000; ++i) {
        queue.push(RawMpvEvent{RawEventKind::PropertyTimePos, i, static_cast<double>(i)});
        if (i == 100) {
            queue.push(RawMpvEvent{RawEventKind::Error, i, 0.0});
        }
        if (i == 2500) {
            queue.push(RawMpvEvent{RawEventKind::EndFile, i, 0.0});
        }
    }
    queue.push(RawMpvEvent{RawEventKind::Shutdown, 9999, 0.0});

    REQUIRE(queue.criticalSize() == 3);
    REQUIRE(queue.propertySize() <= CoalescingEventQueue::kMaxPropertyEvents);
    REQUIRE(queue.droppedPropertyCount() > 0);

    std::vector<RawEventKind> criticalSeen;
    double lastPos = -1.0;
    while (auto ev = queue.pop()) {
        if (ev->kind == RawEventKind::PropertyTimePos) {
            lastPos = ev->timePosSec;
        } else {
            criticalSeen.push_back(ev->kind);
        }
    }

    const std::vector<RawEventKind> expectedCritical{
        RawEventKind::Error,
        RawEventKind::EndFile,
        RawEventKind::Shutdown,
    };
    REQUIRE(criticalSeen == expectedCritical);
    REQUIRE(lastPos == 4999.0);
}

TEST_CASE(
    "MpvEventPump handles event flood, shutdown during pending events, and destroy while loading",
    "[playback][mpv_events]") {
    // 1. Event flood + Shutdown event stops pump cleanly
    {
        std::mutex qMutex;
        std::deque<RawMpvEvent> incoming;
        for (std::uint64_t i = 0; i < 200; ++i) {
            incoming.push_back(
                RawMpvEvent{RawEventKind::PropertyTimePos, i, static_cast<double>(i)});
        }
        incoming.push_back(RawMpvEvent{RawEventKind::EndFile, 201, 0.0});
        incoming.push_back(RawMpvEvent{RawEventKind::Shutdown, 202, 0.0});

        std::mutex doneMutex;
        std::condition_variable doneCv;
        bool sawEndFile = false;
        bool sawShutdown = false;

        MpvEventPump pump(
            [&]() -> RawMpvEvent {
                std::lock_guard<std::mutex> lock(qMutex);
                if (incoming.empty()) {
                    return RawMpvEvent{RawEventKind::None, 0, 0.0};
                }
                RawMpvEvent ev = incoming.front();
                incoming.pop_front();
                return ev;
            },
            [&](const RawMpvEvent& ev) {
                std::lock_guard<std::mutex> lock(doneMutex);
                if (ev.kind == RawEventKind::EndFile) {
                    sawEndFile = true;
                }
                if (ev.kind == RawEventKind::Shutdown) {
                    sawShutdown = true;
                    doneCv.notify_all();
                }
            });

        pump.notifyWakeup();
        {
            std::unique_lock<std::mutex> lock(doneMutex);
            doneCv.wait(lock, [&]() { return sawShutdown; });
        }
        pump.stop();
        REQUIRE(sawEndFile);
        REQUIRE(sawShutdown);
        REQUIRE_FALSE(pump.isRunning());
    }

    // 2. Destroy while loading / pending wakeups from foreign thread (race-free teardown)
    {
        std::atomic<std::uint64_t> counter{0};
        MpvEventPump pump(
            [&]() -> RawMpvEvent {
                const auto n = counter.fetch_add(1);
                if (n < 50) {
                    return RawMpvEvent{RawEventKind::PropertyTimePos, n, static_cast<double>(n)};
                }
                return RawMpvEvent{RawEventKind::None, 0, 0.0};
            },
            [](const RawMpvEvent&) {});

        std::thread foreignProducer([&]() {
            for (int i = 0; i < 10; ++i) {
                pump.notifyWakeup();
            }
        });
        foreignProducer.join();
        pump.stop();
        pump.stop(); // idempotent
        REQUIRE_FALSE(pump.isRunning());
    }
}
