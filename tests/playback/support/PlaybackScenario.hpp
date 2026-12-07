#pragma once

#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/playback/mpv/MpvEngine.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace aurora::tests::playback {

struct ScenarioTimingRecord {
    std::string name{};
    bool needsHw{false};
    bool passed{false};
    std::int64_t durationMs{0};
    std::int64_t timeoutMs{0};
};

class ScenarioTimingLog {
  public:
    static ScenarioTimingLog& instance() {
        static ScenarioTimingLog log;
        return log;
    }

    void record(ScenarioTimingRecord entry) {
        std::lock_guard<std::mutex> lock(mutex_);
        records_.push_back(std::move(entry));
        flushLocked();
    }

    [[nodiscard]] std::vector<ScenarioTimingRecord> records() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return records_;
    }

  private:
    ScenarioTimingLog() = default;

    static std::string escapeJson(std::string_view s) {
        std::string out;
        out.reserve(s.size());
        for (const char c : s) {
            if (c == '\\') {
                out += "\\\\";
            } else if (c == '"') {
                out += "\\\"";
            } else {
                out += c;
            }
        }
        return out;
    }

    void flushLocked() const {
#ifdef AURORA_SCENARIO_TIMINGS_PATH
        const std::filesystem::path outPath(AURORA_SCENARIO_TIMINGS_PATH);
        std::error_code ec;
        if (outPath.has_parent_path()) {
            std::filesystem::create_directories(outPath.parent_path(), ec);
        }
        std::ofstream ofs(outPath, std::ios::trunc);
        if (!ofs.is_open()) {
            return;
        }
        ofs << "{\n  \"scenarios\": [\n";
        for (std::size_t i = 0; i < records_.size(); ++i) {
            const auto& r = records_[i];
            ofs << "    {\"name\": \"" << escapeJson(r.name) << "\""
                << ", \"needsHw\": " << (r.needsHw ? "true" : "false")
                << ", \"passed\": " << (r.passed ? "true" : "false")
                << ", \"durationMs\": " << r.durationMs << ", \"timeoutMs\": " << r.timeoutMs
                << "}";
            if (i + 1 < records_.size()) {
                ofs << ",";
            }
            ofs << "\n";
        }
        ofs << "  ]\n}\n";
#endif
    }

    mutable std::mutex mutex_{};
    std::vector<ScenarioTimingRecord> records_{};
};

class ScenarioContext {
  public:
    explicit ScenarioContext(std::chrono::steady_clock::time_point deadline)
        : deadline_(deadline) {}

    template <typename Pred>
    bool waitUntil(aurora::playback::mpv::MpvEngine& engine,
                   aurora::app::concurrency::ManualDispatcher& dispatcher, Pred&& pred,
                   std::chrono::milliseconds timeout = std::chrono::milliseconds{0}) {
        auto waitDeadline = deadline_;
        if (timeout.count() > 0) {
            const auto customDeadline = std::chrono::steady_clock::now() + timeout;
            if (customDeadline < waitDeadline) {
                waitDeadline = customDeadline;
            }
        }
        while (!pred()) {
            engine.pumpEvents();
            dispatcher.pumpAll();
            if (pred()) {
                return true;
            }
            if (std::chrono::steady_clock::now() >= waitDeadline) {
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return true;
    }

    [[nodiscard]] std::chrono::steady_clock::time_point deadline() const noexcept {
        return deadline_;
    }

  private:
    std::chrono::steady_clock::time_point deadline_;
};

struct PlaybackScenario {
    static constexpr std::int64_t kBaseWaitBudgetMs = 10'000;
    static constexpr std::int64_t kMaxWaitBudgetMs = 30'000;
#if defined(AURORA_SANITIZER_ASAN_OR_UBSAN) || defined(__SANITIZE_ADDRESS__)
    static constexpr std::int64_t kWaitMultiplier = 3;
#elif defined(AURORA_SANITIZER_TSAN) || defined(__SANITIZE_THREAD__)
    static constexpr std::int64_t kWaitMultiplier = 2;
#else
    static constexpr std::int64_t kWaitMultiplier = 1;
#endif
    static constexpr std::chrono::milliseconds kWaitBudgetMs{kBaseWaitBudgetMs * kWaitMultiplier};

    std::string name{};
    std::chrono::milliseconds timeout{std::chrono::seconds(10)};
    bool needsHw{false};
    std::function<void(ScenarioContext&)> body{};
};

inline void runPlaybackScenario(const PlaybackScenario& scenario) {
    REQUIRE(PlaybackScenario::kWaitBudgetMs.count() <= PlaybackScenario::kMaxWaitBudgetMs);
    static std::once_flag budgetPrintOnce;
    std::call_once(budgetPrintOnce, []() {
        std::cerr << "[PlaybackScenario] effective wait budget: "
                  << PlaybackScenario::kWaitBudgetMs.count()
                  << " ms (multiplier=" << PlaybackScenario::kWaitMultiplier << ")\n";
    });

    const auto effectiveTimeout = scenario.timeout * PlaybackScenario::kWaitMultiplier;
    const auto start = std::chrono::steady_clock::now();
    const auto deadline = start + effectiveTimeout;
    ScenarioContext ctx(deadline);
    bool passed = false;
    try {
        scenario.body(ctx);
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start);
        INFO("Scenario '" << scenario.name << "' exceeded hard timeout (" << elapsed.count()
                          << "ms > " << effectiveTimeout.count() << "ms)");
        REQUIRE(elapsed <= effectiveTimeout);
        passed = true;
        ScenarioTimingLog::instance().record(ScenarioTimingRecord{
            .name = scenario.name,
            .needsHw = scenario.needsHw,
            .passed = passed,
            .durationMs = elapsed.count(),
            .timeoutMs = effectiveTimeout.count(),
        });
    } catch (...) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start);
        ScenarioTimingLog::instance().record(ScenarioTimingRecord{
            .name = scenario.name,
            .needsHw = scenario.needsHw,
            .passed = false,
            .durationMs = elapsed.count(),
            .timeoutMs = effectiveTimeout.count(),
        });
        throw;
    }
}

} // namespace aurora::tests::playback
