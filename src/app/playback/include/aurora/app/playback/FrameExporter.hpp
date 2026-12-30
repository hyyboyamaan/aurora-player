#pragma once

#include <aurora/domain/errors/Error.hpp>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace aurora::app::playback {

enum class FrameExportFormat { Png = 0, Jpeg };

enum class FrameExportMode { VideoOnly = 0, WithSubtitles, Window };

struct FrameExportRequest {
    std::string title;
    std::string outputDir;
    std::int64_t positionMs = 0;
    FrameExportFormat format = FrameExportFormat::Png;
    int jpegQuality = 90;
    bool includeSubtitles = true;
    bool overwrite = false;
};

struct FrameExportResult {
    bool ok = false;
    std::string fileName; // Safe basename only; never log raw paths.
    std::int64_t positionMs = 0;
    std::optional<aurora::domain::errors::Error> error;
};

// Note: On Android, destination selection must use scoped storage (SAF / MediaStore);
// that platform path is documented and BLOCKED until physical device testing.
class IFrameExporter {
  public:
    virtual ~IFrameExporter() = default;

    [[nodiscard]] virtual bool supportsExport() const = 0;
    [[nodiscard]] virtual FrameExportResult exportFrame(const FrameExportRequest& request) = 0;
};

[[nodiscard]] std::string sanitizeExportTitle(std::string_view rawTitle);
[[nodiscard]] std::string buildExportFileName(std::string_view rawTitle, std::int64_t positionMs,
                                              FrameExportFormat format);
[[nodiscard]] std::optional<aurora::domain::errors::Error>
validateFrameExportRequest(const FrameExportRequest& request);
[[nodiscard]] FrameExportMode modeForSubtitles(bool includeSubtitles);
[[nodiscard]] std::string toMpvScreenshotMode(FrameExportMode mode);

} // namespace aurora::app::playback
