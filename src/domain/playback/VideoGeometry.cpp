#include <algorithm>
#include <aurora/domain/playback/VideoGeometry.hpp>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace aurora::domain::playback {

namespace {

aurora::domain::errors::Error invalidArg(std::string detail) {
    return aurora::domain::errors::makeError(
        aurora::domain::errors::ErrorCode::ConfigurationInvalid, "error.playback.invalid_geometry",
        std::move(detail));
}

} // namespace

std::optional<aurora::domain::errors::Error> validateVideoGeometry(const VideoGeometry& geometry) {
    if (!std::isfinite(geometry.zoom) || geometry.zoom < VideoGeometry::kMinZoom ||
        geometry.zoom > VideoGeometry::kMaxZoom) {
        return invalidArg("zoom out of range");
    }
    if (!std::isfinite(geometry.panX) || !std::isfinite(geometry.panY) ||
        geometry.panX < VideoGeometry::kMinPan || geometry.panX > VideoGeometry::kMaxPan ||
        geometry.panY < VideoGeometry::kMinPan || geometry.panY > VideoGeometry::kMaxPan) {
        return invalidArg("pan out of range");
    }
    if (geometry.rotationDeg != 0 && geometry.rotationDeg != 90 && geometry.rotationDeg != 180 &&
        geometry.rotationDeg != 270) {
        return invalidArg("rotation must be 0, 90, 180, or 270");
    }
    if (geometry.aspectMode == AspectMode::Custom) {
        if (!std::isfinite(geometry.customAspectRatio) ||
            geometry.customAspectRatio < VideoGeometry::kMinCustomAspect ||
            geometry.customAspectRatio > VideoGeometry::kMaxCustomAspect) {
            return invalidArg("customAspectRatio out of range");
        }
    }
    if (geometry.crop.enabled) {
        if (geometry.crop.x < 0 || geometry.crop.y < 0 || geometry.crop.width <= 0 ||
            geometry.crop.height <= 0) {
            return invalidArg("crop rectangle must have non-negative origin and positive size");
        }
    }
    return std::nullopt;
}

VideoGeometry clampPanAndZoom(VideoGeometry geometry) {
    if (!std::isfinite(geometry.zoom)) {
        geometry.zoom = 0.0;
    } else {
        geometry.zoom = std::clamp(geometry.zoom, VideoGeometry::kMinZoom, VideoGeometry::kMaxZoom);
    }
    geometry.panX = std::isfinite(geometry.panX)
                        ? std::clamp(geometry.panX, VideoGeometry::kMinPan, VideoGeometry::kMaxPan)
                        : 0.0;
    geometry.panY = std::isfinite(geometry.panY)
                        ? std::clamp(geometry.panY, VideoGeometry::kMinPan, VideoGeometry::kMaxPan)
                        : 0.0;
    return geometry;
}

ComposedOrientation composeOrientation(bool renderPathFlipY, int rotationDeg, bool flipH,
                                       bool flipV) {
    const int normalizedRot = ((rotationDeg % 360) + 360) % 360;
    const bool effectiveFlipV = renderPathFlipY ? !flipV : flipV;
    return ComposedOrientation{normalizedRot, flipH, effectiveFlipV};
}

std::string toMpvAspectOverride(const VideoGeometry& geometry) {
    switch (geometry.aspectMode) {
    case AspectMode::Original:
    case AspectMode::Fit:
        return "-1";
    case AspectMode::Fill:
    case AspectMode::Crop:
        return "-1";
    case AspectMode::Stretch:
        return "no";
    case AspectMode::Ratio16x9:
        return "16:9";
    case AspectMode::Ratio4x3:
        return "4:3";
    case AspectMode::Custom: {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(4) << geometry.customAspectRatio;
        return oss.str();
    }
    }
    return "-1";
}

} // namespace aurora::domain::playback
