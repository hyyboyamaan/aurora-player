#pragma once

#include "aurora/app/ISubtitleProvider.hpp"
#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/errors/SensitiveString.hpp"
#include "aurora/domain/logging/ILogger.hpp"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::app::playback {

class SubtitleProviderService {
  public:
    using CredentialLookupFn =
        std::function<domain::errors::Result<std::optional<domain::errors::SensitiveString>>(
            std::string_view)>;

    static constexpr std::size_t kMaxSubtitlePayloadBytes = 2u * 1024u * 1024u;
    static constexpr std::string_view kCredentialKey = "subtitle.provider.api_key";

    SubtitleProviderService(ISubtitleProvider& provider, CredentialLookupFn lookupCredential,
                            domain::logging::ILogger& logger);

    void setOnlineSubtitlesEnabled(bool enabled) noexcept {
        onlineSubtitlesEnabled_ = enabled;
    }
    [[nodiscard]] bool onlineSubtitlesEnabled() const noexcept {
        return onlineSubtitlesEnabled_;
    }

    [[nodiscard]] static std::string buildTransmissionPreview(const SubtitleSearchQuery& query);
    [[nodiscard]] static bool isAllowedExtension(std::string_view ext) noexcept;

    [[nodiscard]] domain::errors::Result<std::vector<SubtitleSearchResult>>
    search(const SubtitleSearchQuery& query);

    [[nodiscard]] domain::errors::Result<SubtitleDownloadPayload>
    downloadValidated(const SubtitleSearchResult& item);

  private:
    ISubtitleProvider& provider_;
    CredentialLookupFn lookupCredential_;
    domain::logging::ILogger& logger_;
    bool onlineSubtitlesEnabled_{false};
};

} // namespace aurora::app::playback
