#include "aurora/plugins/PluginHost.hpp"

#include <catch2/catch_test_macros.hpp>
#include <memory>

namespace {

using namespace aurora::plugins;

PluginManifest sampleManifest(std::string id = "org.aurora.now_playing") {
    PluginManifest m;
    m.id = std::move(id);
    m.name = "Now Playing Status";
    m.version = SemVer{1, 0, 0};
    m.author = "Aurora";
    m.apiVersion = kSupportedPluginApiVersion;
    m.minAppVersion = SemVer{0, 1, 0};
    m.requestedCapabilities = {"playback.read_state", "ui.now_playing_badge"};
    m.entryPoint = "bin/now_playing.wasm";
    m.contentSha256 = sha256Hex("sample");
    return m;
}

} // namespace

TEST_CASE("Slice 120: Constrained plugin host isolates and supervises plugins", "[plugin_host]") {
    SECTION("sample now-playing status plugin runs cleanly within budget") {
        std::uint64_t nowMs = 1000;
        PluginHost host(std::make_unique<ScriptedSandboxRuntime>(SandboxBehavior::NowPlayingStatus),
                        PluginResourceLimits{}, nullptr, [&]() { return nowMs; });
        REQUIRE(host.start(sampleManifest()).isOk());
        REQUIRE(host.state() == PluginHostState::Running);

        auto res = host.dispatchEvent("track.changed", "Symphony No. 9");
        REQUIRE(res.isOk());
        REQUIRE(res.value().find("[Plugin: org.aurora.now_playing]") != std::string::npos);

        host.stop();
        REQUIRE(host.state() == PluginHostState::Stopped);
    }

    SECTION("hostile infinite loop, memory bomb, and output spam fault cleanly") {
        PluginHost loopHost(
            std::make_unique<ScriptedSandboxRuntime>(SandboxBehavior::InfiniteLoop));
        REQUIRE(loopHost.start(sampleManifest("org.aurora.hostile.loop")).isOk());
        REQUIRE(loopHost.dispatchEvent("tick", "").isErr());
        REQUIRE(loopHost.state() == PluginHostState::Faulted);

        PluginHost memHost(std::make_unique<ScriptedSandboxRuntime>(SandboxBehavior::MemoryBomb));
        REQUIRE(memHost.start(sampleManifest("org.aurora.hostile.mem")).isErr());
        REQUIRE(memHost.state() == PluginHostState::Faulted);

        PluginHost spamHost(std::make_unique<ScriptedSandboxRuntime>(SandboxBehavior::OutputSpam));
        REQUIRE(spamHost.start(sampleManifest("org.aurora.hostile.spam")).isOk());
        REQUIRE(spamHost.dispatchEvent("tick", "").isErr());
        REQUIRE(spamHost.state() == PluginHostState::Faulted);
    }

    SECTION("message rate limit protects host from flood") {
        std::uint64_t nowMs = 5000;
        PluginResourceLimits limits;
        limits.maxMessagesPerSecond = 3;
        PluginHost host(std::make_unique<ScriptedSandboxRuntime>(SandboxBehavior::NowPlayingStatus),
                        limits, nullptr, [&]() { return nowMs; });
        REQUIRE(host.start(sampleManifest()).isOk());

        REQUIRE(host.dispatchEvent("ping", "1").isOk());
        REQUIRE(host.dispatchEvent("ping", "2").isOk());
        REQUIRE(host.dispatchEvent("ping", "3").isOk());
        REQUIRE(host.dispatchEvent("ping", "4").isErr());

        nowMs += 1000;
        REQUIRE(host.dispatchEvent("ping", "5").isOk());
    }

    SECTION("restart backoff and max restart cap prevent silent crash loops") {
        std::uint64_t nowMs = 1000;
        PluginResourceLimits limits;
        limits.maxRestarts = 2;
        limits.baseBackoffMs = 100;
        PluginHost host(std::make_unique<ScriptedSandboxRuntime>(SandboxBehavior::RuntimeCrash),
                        limits, nullptr, [&]() { return nowMs; });

        REQUIRE(host.start(sampleManifest("org.aurora.flaky")).isOk());
        REQUIRE(host.dispatchEvent("tick", "").isErr());
        REQUIRE(host.state() == PluginHostState::Faulted);

        REQUIRE(host.tryRestart().isOk());
        REQUIRE(host.restartCount() == 1);
        REQUIRE(host.dispatchEvent("tick", "").isErr());

        // Backoff (200 ms) has not elapsed yet
        REQUIRE(host.tryRestart().isErr());

        nowMs += 250;
        REQUIRE(host.tryRestart().isOk());
        REQUIRE(host.restartCount() == 2);
        REQUIRE(host.dispatchEvent("tick", "").isErr());

        nowMs += 1000;
        REQUIRE(host.tryRestart().isErr());
    }
}
