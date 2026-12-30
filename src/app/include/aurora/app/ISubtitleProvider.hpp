#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/errors/SensitiveString.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace aurora::app {

struct SubtitleSearchQuery {
    std::string title;
    std::string languageIso639; // e.g. "en", "es", "ja"
    std::optional<std::string> mediaHashHex;
    bool userConfirmedTransmission{false};
};

struct SubtitleSearchResult {
    std::string providerId;
    std::string subtitleId;
    std::string title;
    std::string language;
    std::string formatExtension; // "srt", "vtt", "ass", "ssa"
    std::string attributionText;
    std::int64_t downloadCount{0};
};

struct SubtitleRateLimitHint {
    int remainingRequests{0};
    int retryAfterSeconds{0};
};

struct SubtitleDownloadPayload {
    std::string filename;
    std::string formatExtension;
    std::string contentUtf8;
    std::string attributionText;
};

class ISubtitleProvider {
  public:
    virtual ~ISubtitleProvider() = default;

    [[nodiscard]] virtual std::string providerName() const = 0;
    [[nodiscard]] virtual std::string attributionNotice() const = 0;
    [[nodiscard]] virtual SubtitleRateLimitHint rateLimitHint() const noexcept = 0;

    [[nodiscard]] virtual domain::errors::Result<std::vector<SubtitleSearchResult>>
    search(const SubtitleSearchQuery& query, const domain::errors::SensitiveString& apiKey) = 0;

    [[nodiscard]] virtual domain::errors::Result<SubtitleDownloadPayload>
    download(const SubtitleSearchResult& item, const domain::errors::SensitiveString& apiKey) = 0;
};

} // namespace aurora::app
