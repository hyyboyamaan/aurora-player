#include "aurora/plugins/CapabilityBroker.hpp"

#include <catch2/catch_test_macros.hpp>
#include <vector>

namespace {

using namespace aurora::plugins;
using aurora::domain::errors::Result;

} // namespace

TEST_CASE("Slice 121: Capability broker and audited IPC", "[plugin_broker]") {
    std::uint64_t nowMs = 1000;
    CapabilityBroker broker([&]() { return nowMs; });
    broker.registerHandler(
        "playback.read_state", "get_state",
        [](std::string_view, std::string_view) { return Result<std::string>::ok("Playing"); });
    broker.registerHandler(
        "network.allowlisted_http", "get",
        [](std::string_view, std::string_view) { return Result<std::string>::ok("200 OK"); });

    const std::string pluginId = "org.aurora.now_playing";

    SECTION("privilege escalation fails closed when capability not granted") {
        auto frame = encodeIpcFrame(IpcFrame{1, 1, "playback.read_state", "get_state", ""});
        REQUIRE(frame.isOk());
        auto res = broker.handleIpcCall(pluginId, frame.value());
        REQUIRE(res.isErr());
        REQUIRE_FALSE(broker.auditLog().empty());
        REQUIRE_FALSE(broker.auditLog().back().allowed);
    }

    SECTION("deny-all mode blocks even granted capabilities") {
        broker.grantCapability(pluginId, "playback.read_state");
        broker.setDenyAllMode(true);

        auto frame = encodeIpcFrame(IpcFrame{1, 1, "playback.read_state", "get_state", ""});
        REQUIRE(frame.isOk());
        REQUIRE(broker.handleIpcCall(pluginId, frame.value()).isErr());

        broker.setDenyAllMode(false);
        auto frame2 = encodeIpcFrame(IpcFrame{1, 2, "playback.read_state", "get_state", ""});
        REQUIRE(frame2.isOk());
        auto okRes = broker.handleIpcCall(pluginId, frame2.value());
        REQUIRE(okRes.isOk());
        REQUIRE(okRes.value() == "Playing");
        REQUIRE(broker.auditLog().back().allowed);
    }

    SECTION("immediate revocation blocks in-flight and subsequent calls") {
        broker.grantCapability(pluginId, "playback.read_state");
        broker.registerHandler("playback.read_state", "revoke_midflight",
                               [&](std::string_view id, std::string_view) {
                                   broker.revokeCapability(id, "playback.read_state");
                                   return Result<std::string>::ok("ShouldNotDeliver");
                               });

        auto frame = encodeIpcFrame(IpcFrame{1, 1, "playback.read_state", "revoke_midflight", ""});
        REQUIRE(frame.isOk());
        REQUIRE(broker.handleIpcCall(pluginId, frame.value()).isErr());
        REQUIRE_FALSE(broker.hasCapability(pluginId, "playback.read_state"));
    }

    SECTION("replayed, malformed, and oversized IPC frames are rejected") {
        broker.grantCapability(pluginId, "playback.read_state");

        auto f1 = encodeIpcFrame(IpcFrame{1, 10, "playback.read_state", "get_state", ""});
        REQUIRE(f1.isOk());
        REQUIRE(broker.handleIpcCall(pluginId, f1.value()).isOk());
        // Replay same sequenceId
        REQUIRE(broker.handleIpcCall(pluginId, f1.value()).isErr());

        // Truncated frame
        std::vector<std::uint8_t> truncated = f1.value();
        truncated.pop_back();
        REQUIRE(decodeIpcFrame(truncated).isErr());
        REQUIRE(broker.handleIpcCall(pluginId, truncated).isErr());

        // Oversized payload
        IpcFrame huge{1, 11, "playback.read_state", "get_state",
                      std::string(kMaxIpcFrameBytes, 'A')};
        REQUIRE(encodeIpcFrame(huge).isErr());
    }

    SECTION("confused-deputy and SSRF network calls are blocked") {
        broker.grantCapability(pluginId, "network.allowlisted_http");
        broker.setNetworkAllowlist(pluginId, {"api.musicbrainz.org", "127.0.0.1", "localhost"});

        auto httpFrame = encodeIpcFrame(
            IpcFrame{1, 1, "network.allowlisted_http", "get", "http://api.musicbrainz.org/ws/2"});
        REQUIRE(broker.handleIpcCall(pluginId, httpFrame.value()).isErr());

        auto ssrfFrame = encodeIpcFrame(
            IpcFrame{1, 2, "network.allowlisted_http", "get", "https://127.0.0.1/admin"});
        REQUIRE(broker.handleIpcCall(pluginId, ssrfFrame.value()).isErr());

        auto unapprovedHost = encodeIpcFrame(
            IpcFrame{1, 3, "network.allowlisted_http", "get", "https://evil.example.com/steal"});
        REQUIRE(broker.handleIpcCall(pluginId, unapprovedHost.value()).isErr());

        auto allowedHost = encodeIpcFrame(
            IpcFrame{1, 4, "network.allowlisted_http", "get", "https://api.musicbrainz.org/ws/2"});
        REQUIRE(broker.handleIpcCall(pluginId, allowedHost.value()).isOk());
    }
}
