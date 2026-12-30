#include "aurora/domain/playback/HwdecFallbackPolicy.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace aurora::domain::playback;

TEST_CASE("Slice 104: HwdecFallbackPolicy handles init/mid-stream failures and prevents flip-flop",
          "[playback][hwdec_fallback]") {
    HwdecFallbackPolicy policy;
    policy.beginItem("item-1");
    REQUIRE(policy.shouldUseHardwareFor("av1", "d3d11va"));

    // Mid-stream failure triggers one-shot fallback preserving position.
    const auto d1 = policy.onHwdecFailure(HwdecFailureKind::MidStreamDecodeError, "av1", "d3d11va",
                                          std::chrono::milliseconds{42500});
    REQUIRE(d1.shouldFallback);
    REQUIRE(d1.resumePosition == std::chrono::milliseconds{42500});
    REQUIRE(d1.noticeText == "Using software decoding");
    REQUIRE_FALSE(policy.shouldUseHardwareFor("av1", "d3d11va"));

    // Second failure on same item does not retry/flip-flop.
    const auto d2 = policy.onHwdecFailure(HwdecFailureKind::InitFailed, "av1", "d3d11va",
                                          std::chrono::milliseconds{43000});
    REQUIRE_FALSE(d2.shouldFallback);

    // New item remembers failed (av1, d3d11va) combo for the session, but allows h264.
    policy.beginItem("item-2");
    REQUIRE_FALSE(policy.shouldUseHardwareFor("av1", "d3d11va"));
    REQUIRE(policy.shouldUseHardwareFor("h264", "d3d11va"));

    // Forced software mode (--hwdec=no).
    policy.setForceSoftwareOnly(true);
    REQUIRE_FALSE(policy.shouldUseHardwareFor("h264", "d3d11va"));
}
