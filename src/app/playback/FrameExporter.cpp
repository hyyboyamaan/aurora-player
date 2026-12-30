#include <algorithm>
#include <array>
#include <aurora/app/playback/FrameExporter.hpp>
#include <cctype>
#include <iomanip>
#include <sstream>

namespace aurora::app::playback {

namespace {

bool isWindowsReservedName(std::string_view name) {
    std::string upper;
    upper.reserve(name.size());
    for (char ch : name) {
        if (ch == '.') {
            break;
        }
        upper.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(ch))));
    }
    static constexpr std::array<std::string_view, 22> kReserved = {
        "CON",  "PRN",  "AUX",  "NUL",  "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7",
        "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9",
    };
    return std::find(kReserved.begin(), kReserved.end(), upper) != kReserved.end();
}

bool containsTraversal(std::string_view path) {
    return path.find("..") != std::string_view::npos;
}

} // namespace

std::string sanitizeExportTitle(std::string_view rawTitle) {
    std::string out;
    out.reserve(rawTitle.size());
    for (char ch : rawTitle) {
        const auto uch = static_cast<unsigned char>(ch);
        if (uch < 0x20 || ch == '/' || ch == '\\' || ch == '<' || ch == '>' || ch == ':' ||
            ch == '"' || ch == '|' || ch == '?' || ch == '*') {
            out.push_back('_');
        } else {
            out.push_back(ch);
        }
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) {
        out.pop_back();
    }
    if (out.empty() || out == "." || out == ".." || isWindowsReservedName(out)) {
        return "aurora_frame";
    }
    return out;
}

std::string buildExportFileName(std::string_view rawTitle, std::int64_t positionMs,
                                FrameExportFormat format) {
    const std::int64_t clampedMs = std::max<std::int64_t>(0, positionMs);
    const std::int64_t totalSeconds = clampedMs / 1000;
    const std::int64_t msPart = clampedMs % 1000;
    const std::int64_t hours = totalSeconds / 3600;
    const std::int64_t minutes = (totalSeconds % 3600) / 60;
    const std::int64_t seconds = totalSeconds % 60;

    std::ostringstream oss;
    oss << sanitizeExportTitle(rawTitle) << "_" << std::setw(2) << std::setfill('0') << hours
        << std::setw(2) << std::setfill('0') << minutes << std::setw(2) << std::setfill('0')
        << seconds << "_" << std::setw(3) << std::setfill('0') << msPart
        << (format == FrameExportFormat::Png ? ".png" : ".jpg");
    return oss.str();
}

std::optional<aurora::domain::errors::Error>
validateFrameExportRequest(const FrameExportRequest& request) {
    if (request.outputDir.empty() || containsTraversal(request.outputDir)) {
        return aurora::domain::errors::makeError(
            aurora::domain::errors::ErrorCode::ConfigurationInvalid,
            "error.playback.invalid_export_dir", "output directory empty or contains traversal");
    }
    if (request.jpegQuality < 0 || request.jpegQuality > 100) {
        return aurora::domain::errors::makeError(
            aurora::domain::errors::ErrorCode::ConfigurationInvalid,
            "error.playback.invalid_jpeg_quality", "jpegQuality must be in 0..100");
    }
    if (request.positionMs < 0) {
        return aurora::domain::errors::makeError(
            aurora::domain::errors::ErrorCode::ConfigurationInvalid,
            "error.playback.invalid_position", "positionMs must be non-negative");
    }
    return std::nullopt;
}

FrameExportMode modeForSubtitles(bool includeSubtitles) {
    return includeSubtitles ? FrameExportMode::WithSubtitles : FrameExportMode::VideoOnly;
}

std::string toMpvScreenshotMode(FrameExportMode mode) {
    switch (mode) {
    case FrameExportMode::VideoOnly:
        return "video";
    case FrameExportMode::WithSubtitles:
        return "subtitles";
    case FrameExportMode::Window:
        return "window";
    }
    return "subtitles";
}

} // namespace aurora::app::playback
