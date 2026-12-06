#pragma once

// Domain media models must remain pure C++20 (no Qt, libmpv, or OS platform headers)
// so domain invariants are engine-agnostic and headlessly testable across all targets.

#include "aurora/domain/errors/Result.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <variant>

namespace aurora::domain::media {

enum class LocatorKind : std::uint8_t {
    LocalPath,
    ContentUri,
    NetworkUrl,
};

struct LocalPath {
    std::string path;
    bool operator==(const LocalPath&) const = default;
};

struct ContentUri {
    std::string uri;
    bool operator==(const ContentUri&) const = default;
};

struct NetworkUrl {
    std::string url;
    bool operator==(const NetworkUrl&) const = default;
};

class MediaLocator {
  public:
    using Variant = std::variant<LocalPath, ContentUri, NetworkUrl>;

    [[nodiscard]] static errors::Result<MediaLocator> fromLocalPath(std::string path);
    [[nodiscard]] static errors::Result<MediaLocator> fromContentUri(std::string uri);
    [[nodiscard]] static errors::Result<MediaLocator> fromNetworkUrl(std::string url);

    [[nodiscard]] LocatorKind kind() const noexcept;
    [[nodiscard]] bool isLocalPath() const noexcept {
        return kind() == LocatorKind::LocalPath;
    }
    [[nodiscard]] bool isContentUri() const noexcept {
        return kind() == LocatorKind::ContentUri;
    }
    [[nodiscard]] bool isNetworkUrl() const noexcept {
        return kind() == LocatorKind::NetworkUrl;
    }

    [[nodiscard]] const LocalPath* asLocalPath() const noexcept {
        return std::get_if<LocalPath>(&value_);
    }
    [[nodiscard]] const ContentUri* asContentUri() const noexcept {
        return std::get_if<ContentUri>(&value_);
    }
    [[nodiscard]] const NetworkUrl* asNetworkUrl() const noexcept {
        return std::get_if<NetworkUrl>(&value_);
    }

    [[nodiscard]] std::string_view rawString() const noexcept;

    bool operator==(const MediaLocator&) const = default;

  private:
    explicit MediaLocator(Variant value) : value_(std::move(value)) {}
    Variant value_;
};

} // namespace aurora::domain::media
