#include <aurora/domain/playback/VideoGeometry.hpp>
#include <catch2/catch_test_macros.hpp>
#include <limits>

using aurora::domain::playback::AspectMode;
using aurora::domain::playback::clampPanAndZoom;
using aurora::domain::playback::composeOrientation;
using aurora::domain::playback::CropRect;
using aurora::domain::playback::defaultVideoGeometry;
using aurora::domain::playback::toMpvAspectOverride;
using aurora::domain::playback::validateVideoGeometry;
using aurora::domain::playback::VideoGeometry;
using aurora::domain::playback::VideoGeometryCapabilities;

TEST_CASE("Slice 163: VideoGeometry validates valid and invalid inputs", "[geometry]") {
    const auto defaults = defaultVideoGeometry();
    REQUIRE_FALSE(validateVideoGeometry(defaults).has_value());
    REQUIRE(toMpvAspectOverride(defaults) == "-1");

    VideoGeometry custom = defaults;
    custom.aspectMode = AspectMode::Custom;
    custom.customAspectRatio = 2.39;
    custom.rotationDeg = 90;
    custom.flipH = true;
    custom.zoom = 1.5;
    custom.panX = -0.5;
    custom.panY = 0.5;
    custom.crop = CropRect{10, 20, 1280, 720, true};
    REQUIRE_FALSE(validateVideoGeometry(custom).has_value());

    SECTION("Rejects NaN and infinity") {
        VideoGeometry nanZoom = defaults;
        nanZoom.zoom = std::numeric_limits<double>::quiet_NaN();
        REQUIRE(validateVideoGeometry(nanZoom).has_value());

        VideoGeometry infPan = defaults;
        infPan.panX = std::numeric_limits<double>::infinity();
        REQUIRE(validateVideoGeometry(infPan).has_value());
    }

    SECTION("Rejects invalid rotation, out-of-range zoom/pan, and invalid crop") {
        VideoGeometry badRot = defaults;
        badRot.rotationDeg = 45;
        REQUIRE(validateVideoGeometry(badRot).has_value());

        VideoGeometry badZoom = defaults;
        badZoom.zoom = 10.0;
        REQUIRE(validateVideoGeometry(badZoom).has_value());

        VideoGeometry badPan = defaults;
        badPan.panY = 1.5;
        REQUIRE(validateVideoGeometry(badPan).has_value());

        VideoGeometry badCrop = defaults;
        badCrop.crop = CropRect{-1, 0, 100, 100, true};
        REQUIRE(validateVideoGeometry(badCrop).has_value());

        VideoGeometry zeroCrop = defaults;
        zeroCrop.crop = CropRect{0, 0, 0, 100, true};
        REQUIRE(validateVideoGeometry(zeroCrop).has_value());

        VideoGeometry badCustom = defaults;
        badCustom.aspectMode = AspectMode::Custom;
        badCustom.customAspectRatio = 0.0;
        REQUIRE(validateVideoGeometry(badCustom).has_value());
    }

    SECTION("Clamp pan and zoom keeps video inside viewport") {
        VideoGeometry g = defaults;
        g.zoom = 99.0;
        g.panX = -4.0;
        g.panY = 4.0;
        const auto clamped = clampPanAndZoom(g);
        REQUIRE(clamped.zoom == VideoGeometry::kMaxZoom);
        REQUIRE(clamped.panX == VideoGeometry::kMinPan);
        REQUIRE(clamped.panY == VideoGeometry::kMaxPan);
    }
}

TEST_CASE("Slice 163: Orientation composition with render-path Y flip and capabilities",
          "[geometry]") {
    const auto c1 = composeOrientation(true, 90, false, false);
    REQUIRE(c1.rotationDeg == 90);
    REQUIRE_FALSE(c1.flipH);
    REQUIRE(c1.flipV);

    const auto c2 = composeOrientation(true, 180, true, true);
    REQUIRE(c2.rotationDeg == 180);
    REQUIRE(c2.flipH);
    REQUIRE_FALSE(c2.flipV);

    VideoGeometryCapabilities caps{};
    caps.crop = false;
    REQUIRE(caps.aspectOverride);
    REQUIRE_FALSE(caps.crop);

    VideoGeometry g169{};
    g169.aspectMode = AspectMode::Ratio16x9;
    REQUIRE(toMpvAspectOverride(g169) == "16:9");
}
