#include <aurora/app/playback/FrameExporter.hpp>
#include <catch2/catch_test_macros.hpp>

using aurora::app::playback::buildExportFileName;
using aurora::app::playback::FrameExportFormat;
using aurora::app::playback::FrameExportMode;
using aurora::app::playback::FrameExportRequest;
using aurora::app::playback::FrameExportResult;
using aurora::app::playback::IFrameExporter;
using aurora::app::playback::modeForSubtitles;
using aurora::app::playback::sanitizeExportTitle;
using aurora::app::playback::toMpvScreenshotMode;
using aurora::app::playback::validateFrameExportRequest;

namespace {

class FakeFrameExporter final : public IFrameExporter {
  public:
    bool supported = true;
    bool failPermission = false;

    bool supportsExport() const override {
        return supported;
    }

    FrameExportResult exportFrame(const FrameExportRequest& request) override {
        if (!supported) {
            return FrameExportResult{
                false,
                {},
                request.positionMs,
                aurora::domain::errors::makeError(
                    aurora::domain::errors::ErrorCode::PlatformUnavailable,
                    "error.playback.export_unsupported", "screenshot unavailable"),
            };
        }
        if (auto err = validateFrameExportRequest(request)) {
            return FrameExportResult{false, {}, request.positionMs, err};
        }
        if (failPermission) {
            return FrameExportResult{
                false,
                {},
                request.positionMs,
                aurora::domain::errors::makeError(
                    aurora::domain::errors::ErrorCode::FilePermissionDenied,
                    "error.playback.export_permission_denied", "permission denied"),
            };
        }
        return FrameExportResult{
            true,
            buildExportFileName(request.title, request.positionMs, request.format),
            request.positionMs,
            std::nullopt,
        };
    }
};

} // namespace

TEST_CASE("Slice 166: Filename sanitization rejects traversal and Windows reserved names",
          "[frame_export]") {
    REQUIRE(sanitizeExportTitle("CON") == "aurora_frame");
    REQUIRE(sanitizeExportTitle("nul.txt") == "aurora_frame");
    REQUIRE(sanitizeExportTitle("LPT1") == "aurora_frame");
    REQUIRE(sanitizeExportTitle("..") == "aurora_frame");
    REQUIRE(sanitizeExportTitle("a/b\\c:d*e?f") == "a_b_c_d_e_f");

    REQUIRE(buildExportFileName("My Movie", 65'432, FrameExportFormat::Png) ==
            "My Movie_000105_432.png");
    REQUIRE(buildExportFileName("CON", 0, FrameExportFormat::Jpeg) ==
            "aurora_frame_000000_000.jpg");
}

TEST_CASE("Slice 166: FrameExportRequest validation and FakeFrameExporter", "[frame_export]") {
    REQUIRE(toMpvScreenshotMode(modeForSubtitles(true)) == "subtitles");
    REQUIRE(toMpvScreenshotMode(modeForSubtitles(false)) == "video");
    REQUIRE(toMpvScreenshotMode(FrameExportMode::Window) == "window");

    FakeFrameExporter exporter;
    FrameExportRequest valid{};
    valid.title = "Episode 01";
    valid.outputDir = "screenshots";
    valid.positionMs = 12'345;
    valid.format = FrameExportFormat::Jpeg;
    valid.jpegQuality = 92;

    const auto okRes = exporter.exportFrame(valid);
    REQUIRE(okRes.ok);
    REQUIRE(okRes.fileName == "Episode 01_000012_345.jpg");
    REQUIRE(okRes.positionMs == 12'345);

    FrameExportRequest badQuality = valid;
    badQuality.jpegQuality = 101;
    REQUIRE(validateFrameExportRequest(badQuality).has_value());

    FrameExportRequest traversalDir = valid;
    traversalDir.outputDir = "../secret";
    REQUIRE(validateFrameExportRequest(traversalDir).has_value());

    exporter.failPermission = true;
    const auto permRes = exporter.exportFrame(valid);
    REQUIRE_FALSE(permRes.ok);
    REQUIRE(permRes.error.has_value());
    REQUIRE(permRes.error->code == aurora::domain::errors::ErrorCode::FilePermissionDenied);
}
