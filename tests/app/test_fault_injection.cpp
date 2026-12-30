#include "aurora/app/playback/EngineSupervisor.hpp"

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

using namespace aurora::app::playback;
using aurora::domain::errors::Result;

} // namespace

TEST_CASE("Slice 135: Engine supervision, fault injection, and crash-safe local reporting",
          "[fault_injection]") {
    SECTION("watchdog detects engine hang and supervisor recovers with position restore") {
        EngineSupervisorConfig cfg;
        cfg.commandTimeoutMs = 1000;
        cfg.maxRetriesPerItem = 2;
        cfg.maxRetriesPerSession = 4;
        EngineSupervisor sup(cfg);

        sup.setActiveItem("track-1");
        sup.updateLastPosition(42'500);
        sup.beginCommand(10'000);
        REQUIRE_FALSE(sup.isCommandTimedOut(10'500));
        REQUIRE(sup.isCommandTimedOut(11'500));

        bool recreated = false;
        std::int64_t restoredPos = 0;
        auto res = sup.recoverFromFault(
            "command watchdog timeout",
            [&]() {
                recreated = true;
                return Result<void>::ok();
            },
            [&](std::int64_t pos) {
                restoredPos = pos;
                return Result<void>::ok();
            });
        REQUIRE(res.isOk());
        REQUIRE(recreated);
        REQUIRE(restoredPos == 42'500);
        REQUIRE(sup.status() == EngineHealthStatus::Healthy);
        REQUIRE(sup.itemRetryCount() == 1);
    }

    SECTION("repeated crashes hit retry ceiling and escalate cleanly") {
        EngineSupervisorConfig cfg;
        cfg.maxRetriesPerItem = 1;
        cfg.maxRetriesPerSession = 3;
        EngineSupervisor sup(cfg);

        sup.setActiveItem("corrupt.mkv");
        REQUIRE(sup.recoverFromFault(
                       "segfault 1", []() { return Result<void>::ok(); }, nullptr)
                    .isOk());

        auto escalated =
            sup.recoverFromFault("segfault 2", []() { return Result<void>::ok(); }, nullptr);
        REQUIRE(escalated.isErr());
        REQUIRE(sup.status() == EngineHealthStatus::Escalated);
        REQUIRE(sup.lastEscalation().actions.size() == 3);
    }

    SECTION("local crash report is atomic and redacted") {
        const auto dir = std::filesystem::temp_directory_path() / "aurora_slice135_crash";
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);

        auto res = LocalCrashReporter::writeRedactedReport(
            dir, R"(engine crashed opening C:\Users\Alice\movie.mkv)",
            {"url=https://user:secret@cdn.example.com/live"});
        REQUIRE(res.isOk());
        REQUIRE(std::filesystem::exists(res.value()));

        std::ifstream ifs(res.value());
        const std::string body((std::istreambuf_iterator<char>(ifs)),
                               std::istreambuf_iterator<char>());
        REQUIRE(body.find("Alice") == std::string::npos);
        REQUIRE(body.find("secret") == std::string::npos);
        REQUIRE(body.find("<redacted-path>") != std::string::npos);
        REQUIRE(body.find("<redacted-url>") != std::string::npos);

        std::filesystem::remove_all(dir, ec);
    }
}
