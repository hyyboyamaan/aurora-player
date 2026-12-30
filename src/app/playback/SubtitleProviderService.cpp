#include "aurora/app/playback/SubtitleProviderService.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <cctype>
#include <sstream>

namespace aurora::app::playback {

using namespace aurora::domain::errors;
using namespace aurora::domain::logging;

namespace {

std::string toLowerAscii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char ch : s) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    return out;
}

std::string sanitizeSubtitleText(std::string_view raw) {
    std::string out;
    out.reserve(raw.size());
    for (char ch : raw) {
        const auto uch = static_cast<unsigned char>(ch);
        if (uch < 0x20 && ch != '\n' && ch != '\r' && ch != '\t') {
            continue;
        }
        if (uch == 0x7F) {
            continue;
        }
        out.push_back(ch);
    }
    return out;
}

} // namespace

SubtitleProviderService::SubtitleProviderService(ISubtitleProvider& provider,
                                                 CredentialLookupFn lookupCredential,
                                                 ILogger& logger)
    : provider_(provider), lookupCredential_(std::move(lookupCredential)), logger_(logger) {}

std::string SubtitleProviderService::buildTransmissionPreview(const SubtitleSearchQuery& query) {
    std::ostringstream oss;
    oss << "Title: " << query.title << " | Language: " << query.languageIso639;
    if (query.mediaHashHex.has_value() && !query.mediaHashHex->empty()) {
        oss << " | Hash: " << *query.mediaHashHex;
    }
    return oss.str();
}

bool SubtitleProviderService::isAllowedExtension(std::string_view ext) noexcept {
    const auto lower = toLowerAscii(ext);
    return lower == "srt" || lower == "vtt" || lower == "ass" || lower == "ssa";
}

Result<std::vector<SubtitleSearchResult>>
SubtitleProviderService::search(const SubtitleSearchQuery& query) {
    if (!onlineSubtitlesEnabled_) {
        return Result<std::vector<SubtitleSearchResult>>::err(
            makeError(ErrorCode::PlatformPermissionDenied, "error.subtitles.online_disabled",
                      "Online subtitles are disabled", false));
    }
    if (!query.userConfirmedTransmission) {
        return Result<std::vector<SubtitleSearchResult>>::err(
            makeError(ErrorCode::PlatformPermissionDenied, "error.subtitles.consent_required",
                      "User confirmation required before online subtitle search", false));
    }

    auto keyRes = lookupCredential_(kCredentialKey);
    if (keyRes.isErr()) {
        return Result<std::vector<SubtitleSearchResult>>::err(keyRes.error());
    }
    if (!keyRes.value().has_value() || keyRes.value()->empty()) {
        return Result<std::vector<SubtitleSearchResult>>::err(
            makeError(ErrorCode::ConfigurationInvalid, "error.subtitles.missing_api_key",
                      "Subtitle provider API key is not configured", false));
    }

    AURORA_LOG_INFO(logger_, "subtitles.provider", "performing user-confirmed subtitle search",
                    makeField("provider", provider_.providerName()),
                    makeField("language", query.languageIso639),
                    makeField("api_key", SensitiveString::redactedPlaceholder()));

    return provider_.search(query, *keyRes.value());
}

Result<SubtitleDownloadPayload>
SubtitleProviderService::downloadValidated(const SubtitleSearchResult& item) {
    if (!onlineSubtitlesEnabled_) {
        return Result<SubtitleDownloadPayload>::err(
            makeError(ErrorCode::PlatformPermissionDenied, "error.subtitles.online_disabled",
                      "Online subtitles are disabled", false));
    }
    if (!isAllowedExtension(item.formatExtension)) {
        return Result<SubtitleDownloadPayload>::err(
            makeError(ErrorCode::FileUnsupportedFormat, "error.subtitles.unsupported_ext",
                      "Subtitle format extension not allowed", false));
    }

    auto keyRes = lookupCredential_(kCredentialKey);
    if (keyRes.isErr()) {
        return Result<SubtitleDownloadPayload>::err(keyRes.error());
    }
    if (!keyRes.value().has_value() || keyRes.value()->empty()) {
        return Result<SubtitleDownloadPayload>::err(
            makeError(ErrorCode::ConfigurationInvalid, "error.subtitles.missing_api_key",
                      "Subtitle provider API key is not configured", false));
    }

    auto dlRes = provider_.download(item, *keyRes.value());
    if (dlRes.isErr()) {
        return dlRes;
    }

    auto payload = std::move(dlRes.value());
    if (!isAllowedExtension(payload.formatExtension)) {
        return Result<SubtitleDownloadPayload>::err(
            makeError(ErrorCode::FileUnsupportedFormat, "error.subtitles.unsupported_ext",
                      "Downloaded subtitle extension not allowed", false));
    }
    if (payload.contentUtf8.size() > kMaxSubtitlePayloadBytes) {
        return Result<SubtitleDownloadPayload>::err(
            makeError(ErrorCode::FileReadFailed, "error.subtitles.too_large",
                      "Downloaded subtitle exceeds 2 MiB limit", false));
    }
    payload.contentUtf8 = sanitizeSubtitleText(payload.contentUtf8);
    return Result<SubtitleDownloadPayload>::ok(std::move(payload));
}

} // namespace aurora::app::playback
