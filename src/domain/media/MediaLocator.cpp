#include "aurora/domain/media/MediaLocator.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

namespace aurora::domain::media {

namespace {

[[nodiscard]] bool hasEmbeddedNul(std::string_view sv) noexcept {
    return sv.find('\0') != std::string_view::npos;
}

[[nodiscard]] bool startsWithCaseInsensitive(std::string_view text, std::string_view prefix) noexcept {
    if (text.size() < prefix.size()) {
        return false;
    }
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        const auto a = static_cast<unsigned char>(text[i]);
        const auto b = static_cast<unsigned char>(prefix[i]);
        if (std::tolower(a) != std::tolower(b)) {
            return false;
        }
    }
    return true;
}

} // namespace

errors::Result<MediaLocator> MediaLocator::fromLocalPath(std::string path) {
    if (path.empty() || hasEmbeddedNul(path)) {
        return errors::Result<MediaLocator>::err(errors::makeError(
            errors::ErrorCode::ConfigurationInvalid,
            "error.media.invalid_locator",
            "local path is empty or contains NUL"
        ));
    }
    if (startsWithCaseInsensitive(path, "content://")) {
        return errors::Result<MediaLocator>::err(errors::makeError(
            errors::ErrorCode::ConfigurationInvalid,
            "error.media.invalid_locator",
            "content:// URI must use ContentUri, not LocalPath"
        ));
    }
    return errors::Result<MediaLocator>::ok(MediaLocator(LocalPath{std::move(path)}));
}

errors::Result<MediaLocator> MediaLocator::fromContentUri(std::string uri) {
    if (uri.empty() || hasEmbeddedNul(uri) || !startsWithCaseInsensitive(uri, "content://")) {
        return errors::Result<MediaLocator>::err(errors::makeError(
            errors::ErrorCode::ConfigurationInvalid,
            "error.media.invalid_locator",
            "content URI must be non-empty, NUL-free, and start with content://"
        ));
    }
    if (uri.size() <= std::string_view("content://").size()) {
        return errors::Result<MediaLocator>::err(errors::makeError(
            errors::ErrorCode::ConfigurationInvalid,
            "error.media.invalid_locator",
            "content URI missing authority/path"
        ));
    }
    return errors::Result<MediaLocator>::ok(MediaLocator(ContentUri{std::move(uri)}));
}

errors::Result<MediaLocator> MediaLocator::fromNetworkUrl(std::string url) {
    if (url.empty() || hasEmbeddedNul(url)) {
        return errors::Result<MediaLocator>::err(errors::makeError(
            errors::ErrorCode::NetworkInvalidUrl,
            "error.network.invalid_url",
            "network URL is empty or contains NUL"
        ));
    }
    const auto schemeEnd = url.find("://");
    if (schemeEnd == std::string::npos || schemeEnd == 0) {
        return errors::Result<MediaLocator>::err(errors::makeError(
            errors::ErrorCode::NetworkInvalidUrl,
            "error.network.invalid_url",
            "network URL missing scheme"
        ));
    }
    if (startsWithCaseInsensitive(url, "content://") || startsWithCaseInsensitive(url, "file://")) {
        return errors::Result<MediaLocator>::err(errors::makeError(
            errors::ErrorCode::NetworkInvalidUrl,
            "error.network.invalid_url",
            "local/content scheme is not a NetworkUrl"
        ));
    }
    if (url.size() <= schemeEnd + 3) {
        return errors::Result<MediaLocator>::err(errors::makeError(
            errors::ErrorCode::NetworkInvalidUrl,
            "error.network.invalid_url",
            "network URL missing host"
        ));
    }
    return errors::Result<MediaLocator>::ok(MediaLocator(NetworkUrl{std::move(url)}));
}

LocatorKind MediaLocator::kind() const noexcept {
    if (std::holds_alternative<LocalPath>(value_)) {
        return LocatorKind::LocalPath;
    }
    if (std::holds_alternative<ContentUri>(value_)) {
        return LocatorKind::ContentUri;
    }
    return LocatorKind::NetworkUrl;
}

std::string_view MediaLocator::rawString() const noexcept {
    return std::visit(
        [](const auto& loc) -> std::string_view {
            using T = std::decay_t<decltype(loc)>;
            if constexpr (std::is_same_v<T, LocalPath>) {
                return loc.path;
            } else if constexpr (std::is_same_v<T, ContentUri>) {
                return loc.uri;
            } else {
                return loc.url;
            }
        },
        value_
    );
}

} // namespace aurora::domain::media
