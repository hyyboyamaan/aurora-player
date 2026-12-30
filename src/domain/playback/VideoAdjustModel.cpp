#include "aurora/domain/playback/VideoAdjustModel.hpp"

#include <algorithm>

namespace aurora::domain::playback {

bool VideoAdjustCapabilities::supports(VideoAdjustControl ctrl) const noexcept {
    switch (ctrl) {
    case VideoAdjustControl::Brightness:
        return brightness;
    case VideoAdjustControl::Contrast:
        return contrast;
    case VideoAdjustControl::Saturation:
        return saturation;
    case VideoAdjustControl::Hue:
        return hue;
    case VideoAdjustControl::Gamma:
        return gamma;
    }
    return false;
}

bool VideoAdjustCapabilities::anySupported() const noexcept {
    return brightness || contrast || saturation || hue || gamma;
}

VideoAdjustValues VideoAdjustModel::sanitize(const VideoAdjustValues& raw) noexcept {
    VideoAdjustValues out;
    out.brightness =
        std::clamp(raw.brightness, VideoAdjustValues::kMinValue, VideoAdjustValues::kMaxValue);
    out.contrast =
        std::clamp(raw.contrast, VideoAdjustValues::kMinValue, VideoAdjustValues::kMaxValue);
    out.saturation =
        std::clamp(raw.saturation, VideoAdjustValues::kMinValue, VideoAdjustValues::kMaxValue);
    out.hue = std::clamp(raw.hue, VideoAdjustValues::kMinValue, VideoAdjustValues::kMaxValue);
    out.gamma = std::clamp(raw.gamma, VideoAdjustValues::kMinValue, VideoAdjustValues::kMaxValue);
    return out;
}

std::string_view VideoAdjustModel::mpvPropertyName(VideoAdjustControl ctrl) noexcept {
    switch (ctrl) {
    case VideoAdjustControl::Brightness:
        return "brightness";
    case VideoAdjustControl::Contrast:
        return "contrast";
    case VideoAdjustControl::Saturation:
        return "saturation";
    case VideoAdjustControl::Hue:
        return "hue";
    case VideoAdjustControl::Gamma:
        return "gamma";
    }
    return "";
}

std::string_view VideoAdjustModel::explanationNote() noexcept {
    return "Video adjustment results vary by display, codec, and active render path.";
}

bool VideoAdjustModel::setControl(VideoAdjustControl ctrl, int value) noexcept {
    if (!caps_.supports(ctrl)) {
        return false;
    }
    const int clamped =
        std::clamp(value, VideoAdjustValues::kMinValue, VideoAdjustValues::kMaxValue);
    switch (ctrl) {
    case VideoAdjustControl::Brightness:
        values_.brightness = clamped;
        return true;
    case VideoAdjustControl::Contrast:
        values_.contrast = clamped;
        return true;
    case VideoAdjustControl::Saturation:
        values_.saturation = clamped;
        return true;
    case VideoAdjustControl::Hue:
        values_.hue = clamped;
        return true;
    case VideoAdjustControl::Gamma:
        values_.gamma = clamped;
        return true;
    }
    return false;
}

void VideoAdjustModel::resetControl(VideoAdjustControl ctrl) noexcept {
    switch (ctrl) {
    case VideoAdjustControl::Brightness:
        values_.brightness = 0;
        break;
    case VideoAdjustControl::Contrast:
        values_.contrast = 0;
        break;
    case VideoAdjustControl::Saturation:
        values_.saturation = 0;
        break;
    case VideoAdjustControl::Hue:
        values_.hue = 0;
        break;
    case VideoAdjustControl::Gamma:
        values_.gamma = 0;
        break;
    }
}

void VideoAdjustModel::resetAll() noexcept {
    values_ = VideoAdjustValues{};
}

} // namespace aurora::domain::playback
