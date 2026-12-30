#include "aurora/app/SeekPreviewModel.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

using namespace aurora::app;

} // namespace

TEST_CASE("Slice 168: Seek preview edge clamping, chapters, and timestamp-only fallback",
          "[seek_preview]") {
    SeekPreviewModel model;
    model.setChapters({{0, "Intro"}, {60'000, "Chapter 2"}});

    // Left edge clamp
    const auto left = model.evaluateHover(2.0, 160.0, 800.0, 65'000, false, true);
    REQUIRE(left.popupX == 8.0);
    REQUIRE(left.chapterTitle == "Chapter 2");
    REQUIRE(left.hasThumbnail);

    // Right edge clamp
    const auto right = model.evaluateHover(798.0, 160.0, 800.0, 10'000, false, true);
    REQUIRE(right.popupX == 632.0);
    REQUIRE(right.chapterTitle == "Intro");

    // Network stream degrades to timestamp-only by default
    const auto net = model.evaluateHover(400.0, 160.0, 800.0, 10'000, true, true);
    REQUIRE_FALSE(net.thumbnailAllowed);
    REQUIRE_FALSE(net.hasThumbnail);
    REQUIRE(net.visible);

    // Disabled thumbnails degrade cleanly to timestamp-only
    model.setEnabled(false);
    const auto disabled = model.evaluateHover(400.0, 160.0, 800.0, 10'000, false, true);
    REQUIRE_FALSE(disabled.hasThumbnail);
    REQUIRE(disabled.visible);
}
