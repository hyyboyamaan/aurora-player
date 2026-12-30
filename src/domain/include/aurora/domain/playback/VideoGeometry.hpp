#pragma once

#include <aurora/domain/errors/Error.hpp>
#include <optional>
#include <string>

namespace aurora::domain::playback {

enum class AspectMode { Original = 0, Fit, Fill, Stretch, Crop, Ratio16x9, Ratio4x3, Custom };

struct CropRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    bool enabled = false;

    bool operator==(const CropRect&) const = default;
};

struct VideoGeometry {
    static constexpr double kMinZoom = -3.0;
    static constexpr double kMaxZoom = 3.0;
    static constexpr double kMinPan = -1.0;
    static constexpr double kMaxPan = 1.0;
    static constexpr double kMinCustomAspect = 0.1;
    static constexpr double kMaxCustomAspect = 10.0;

    AspectMode aspectMode = AspectMode::Original;
    double customAspectRatio = 0.0;
    int rotationDeg = 0;
    bool flipH = false;
    bool flipV = false;
    double zoom = 0.0;
    double panX = 0.0;
    double panY = 0.0;
    CropRect crop{};

    bool operator==(const VideoGeometry&) const = default;
};

struct VideoGeometryCapabilities {
    bool aspectOverride = true;
    bool rotate = true;
    bool flip = true;
    bool zoom = true;
    bool pan = true;
    bool crop = true;
};

struct ComposedOrientation {
    int rotationDeg = 0;
    bool flipH = false;
    bool flipV = false;

    bool operator==(const ComposedOrientation&) const = default;
};

[[nodiscard]] std::optional<aurora::domain::errors::Error>
validateVideoGeometry(const VideoGeometry& geometry);

[[nodiscard]] VideoGeometry clampPanAndZoom(VideoGeometry geometry);

[[nodiscard]] ComposedOrientation composeOrientation(bool renderPathFlipY, int rotationDeg,
                                                     bool flipH, bool flipV);

[[nodiscard]] std::string toMpvAspectOverride(const VideoGeometry& geometry);

[[nodiscard]] inline VideoGeometry defaultVideoGeometry() {
    return VideoGeometry{};
}

} // namespace aurora::domain::playback
