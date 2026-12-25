#include "aurora/platform/AndroidIntentSanitizer.hpp"

#include <algorithm>
#include <cctype>

namespace aurora::platform {

namespace {

std::string toLowerAscii(std::string_view sv) {
    std::string out(sv);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

bool isAllowedScheme(std::string_view uri) {
    const auto colon = uri.find(':');
    if (colon == std::string_view::npos || colon == 0) {
        return false;
    }
    const auto scheme = toLowerAscii(uri.substr(0, colon));
    return scheme == "content" || scheme == "file";
}

bool hasUnsafeCharactersOrTraversal(std::string_view uri) {
    for (const char ch : uri) {
        const auto uch = static_cast<unsigned char>(ch);
        if (uch < 0x20U || uch == 0x7FU) {
            return true;
        }
    }
    return uri.find("..") != std::string_view::npos;
}

bool isAllowedMimeType(std::string_view mime) {
    if (mime.empty()) {
        return true;
    }
    const auto lower = toLowerAscii(mime);
    return lower.starts_with("video/") || lower.starts_with("audio/") ||
           lower == "audio/x-mpegurl" || lower == "application/vnd.apple.mpegurl" ||
           lower == "application/x-mpegurl";
}

} // namespace

SanitizedIntentResult AndroidIntentSanitizer::sanitize(const IncomingIntentInput& input) {
    SanitizedIntentResult res;

    if (input.action == "android.intent.action.VIEW") {
        res.action = AndroidIntentAction::View;
    } else if (input.action == "android.intent.action.SEND") {
        res.action = AndroidIntentAction::Send;
    } else {
        res.rejectReason = "unsupported_action";
        return res;
    }

    const std::string_view candidate =
        (res.action == AndroidIntentAction::Send) ? input.streamUri : input.dataUri;
    if (candidate.empty()) {
        res.rejectReason = "missing_uri";
        return res;
    }
    if (candidate.size() > kMaxUriLength) {
        res.rejectReason = "uri_too_long";
        return res;
    }
    if (hasUnsafeCharactersOrTraversal(candidate)) {
        res.rejectReason = "unsafe_uri_characters_or_traversal";
        return res;
    }
    if (!isAllowedScheme(candidate)) {
        res.rejectReason = "unsupported_scheme";
        return res;
    }
    if (!isAllowedMimeType(input.mimeType)) {
        res.rejectReason = "unsupported_mime_type";
        return res;
    }

    res.accepted = true;
    res.targetUri = std::string(candidate);
    res.shouldPersistPermission = input.historyEnabled && candidate.starts_with("content://");
    return res;
}

} // namespace aurora::platform
