#pragma once

#include <string>
#include <vector>

namespace aurora::app {

struct CompatRedactionOptions final {
    bool redactPaths{true};
    bool redactTitles{true};
    bool redactUrls{true};
    bool redactDeviceNames{true};
};

struct CompatReportInput final {
    std::string osVersion;
    std::string gpuDriver;
    std::string audioDevice;
    std::string appVersion;
    std::string codec;
    std::string container;
    std::string hwdecState;
    std::string mediaTitle;
    std::string filePathOrUrl;
    std::string notes;
    std::vector<std::string> recentLogs;
};

struct CompatReportBundle final {
    std::string privacyNotice;
    std::string reportBody;
    std::vector<std::string> previewDiff;
};

class CompatReportBuilder final {
  public:
    [[nodiscard]] static CompatReportBundle build(const CompatReportInput& input,
                                                  const CompatRedactionOptions& opts = {});
};

} // namespace aurora::app
