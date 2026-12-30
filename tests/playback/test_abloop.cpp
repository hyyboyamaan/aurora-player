#include "aurora/app/playback/ActionRegistry.hpp"
#include "aurora/domain/playback/AbLoopModel.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace aurora::domain::playback;
using namespace aurora::app::playback;

TEST_CASE("Slice 098: AbLoopModel validates order, min length, duration clamping, and wrap",
          "[playback][abloop]") {
    AbLoopModel loop;
    const auto dur = std::chrono::milliseconds{10000};

    // Setting B before A fails.
    REQUIRE(loop.setB(std::chrono::milliseconds{2000}, dur).isErr());

    // Set A at 5000ms, then B at 2000ms -> swaps to A=2000ms, B=5000ms.
    REQUIRE(loop.setA(std::chrono::milliseconds{5000}, dur).isOk());
    REQUIRE(loop.setB(std::chrono::milliseconds{2000}, dur).isOk());
    REQUIRE(loop.state().phase == AbLoopPhase::Active);
    REQUIRE(loop.state().pointA == std::chrono::milliseconds{2000});
    REQUIRE(loop.state().pointB == std::chrono::milliseconds{5000});

    // Reject too-short loop (< 250ms).
    loop.clear();
    REQUIRE(loop.setA(std::chrono::milliseconds{3000}, dur).isOk());
    REQUIRE(loop.setB(std::chrono::milliseconds{3100}, dur).isErr());

    // Clamp beyond duration.
    REQUIRE(loop.setB(std::chrono::milliseconds{25000}, dur).isOk());
    REQUIRE(loop.state().pointB == std::chrono::milliseconds{10000});
    REQUIRE(loop.shouldWrapToA(std::chrono::milliseconds{10000}) ==
            std::chrono::milliseconds{3000});

    // Cycle clears when active.
    REQUIRE(loop.cycle(std::chrono::milliseconds{4000}, dur).isOk());
    REQUIRE(loop.state().phase == AbLoopPhase::Inactive);
}

TEST_CASE("Slice 098: ActionRegistry registers frame step (, .) and A-B loop (L)",
          "[playback][abloop]") {
    ActionRegistry reg;
    REQUIRE(reg.primaryShortcut("playback.frame_step_back") == ",");
    REQUIRE(reg.primaryShortcut("playback.frame_step_forward") == ".");
    REQUIRE(reg.primaryShortcut("playback.ab_loop_cycle") == "L");
}
