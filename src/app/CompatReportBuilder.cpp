#include "aurora/app/CompatReportBuilder.hpp"

#include "aurora/domain/errors/Redaction.hpp"

#include <sstream>

namespace aurora::app {

namespace {

using domain::errors::redactSensitiveText;

} // namespace

CompatReportBundle CompatReportBuilder::build(const CompatReportInput& input,
                                              const CompatRedactionOptions& opts) {
    CompatReportBundle bundle;
    bundle.privacyNotice = "Nothing is sent automatically. Review this redacted preview before "
                           "saving, copying, or opening an issue.";

    const std::string safeAudio =
        opts.redactDeviceNames ? "<redacted-audio-device>" : redactSensitiveText(input.audioDevice);
    const std::string safeTitle =
        opts.redactTitles ? "<redacted-title>" : redactSensitiveText(input.mediaTitle);
    const std::string safeSource = (opts.redactPaths || opts.redactUrls)
                                       ? "<redacted-source>"
                                       : redactSensitiveText(input.filePathOrUrl);

    if (opts.redactDeviceNames && !input.audioDevice.empty()) {
        bundle.previewDiff.push_back("audioDevice: removed -> <redacted-audio-device>");
    }
    if (opts.redactTitles && !input.mediaTitle.empty()) {
        bundle.previewDiff.push_back("mediaTitle: removed -> <redacted-title>");
    }
    if ((opts.redactPaths || opts.redactUrls) && !input.filePathOrUrl.empty()) {
        bundle.previewDiff.push_back("filePathOrUrl: removed -> <redacted-source>");
    }

    std::ostringstream oss;
    oss << "## Aurora Compatibility Report\n"
        << "- OS: " << redactSensitiveText(input.osVersion) << "\n"
        << "- GPU/Driver: " << redactSensitiveText(input.gpuDriver) << "\n"
        << "- Audio Device: " << safeAudio << "\n"
        << "- App Version: " << redactSensitiveText(input.appVersion) << "\n"
        << "- Codec / Container: " << redactSensitiveText(input.codec) << " / "
        << redactSensitiveText(input.container) << "\n"
        << "- HW Decode: " << redactSensitiveText(input.hwdecState) << "\n"
        << "- Title: " << safeTitle << "\n"
        << "- Source: " << safeSource << "\n"
        << "- Notes: " << redactSensitiveText(input.notes) << "\n";

    if (!input.recentLogs.empty()) {
        oss << "\n### Redacted Logs\n";
        for (const auto& line : input.recentLogs) {
            oss << "- " << redactSensitiveText(line) << "\n";
        }
    }

    bundle.reportBody = oss.str();
    return bundle;
}

} // namespace aurora::app
