#include "aurora/platform/AndroidSaf.hpp"

namespace aurora::platform {

bool SafUriValidator::isContentUri(std::string_view uri) noexcept {
    constexpr std::string_view kPrefix = "content://";
    if (uri.size() <= kPrefix.size() || !uri.starts_with(kPrefix)) {
        return false;
    }
    // Reject control characters or whitespace-only authority.
    for (const char ch : uri) {
        const auto uch = static_cast<unsigned char>(ch);
        if (uch < 0x20U || uch == 0x7FU) {
            return false;
        }
    }
    return uri.find("..") == std::string_view::npos;
}

SafResolutionResult
SafUriValidator::validateAndResolve(std::string_view uri, bool historyEnabled,
                                    bool permissionGranted, bool providerTimedOut,
                                    const std::optional<SafDocumentMetadata>& resolvedMeta) {
    SafResolutionResult res;
    if (uri.empty()) {
        res.status = SafUriStatus::Empty;
        res.promptRepick = true;
        res.userMessage = "No media URI provided.";
        return res;
    }
    if (!isContentUri(uri)) {
        res.status = SafUriStatus::InvalidScheme;
        res.promptRepick = true;
        res.userMessage = "Only Android content:// URIs are supported via SAF.";
        return res;
    }
    if (providerTimedOut) {
        res.status = SafUriStatus::ProviderTimeout;
        res.promptRepick = true;
        res.userMessage = "Storage provider timed out. Check connection or pick another file.";
        return res;
    }
    if (!permissionGranted) {
        res.status = SafUriStatus::PermissionRevoked;
        res.promptRepick = true;
        res.userMessage = "File permission expired or was revoked. Please pick the file again.";
        return res;
    }

    res.status = SafUriStatus::Valid;
    res.shouldPersistPermission = historyEnabled;
    res.metadata = resolvedMeta;
    return res;
}

} // namespace aurora::platform
