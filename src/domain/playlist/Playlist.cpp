#include "aurora/domain/playlist/Playlist.hpp"

#include <string_view>
#include <utility>

namespace aurora::domain::playlist {

namespace {

[[nodiscard]] bool hasNul(std::string_view sv) noexcept {
    return sv.find('\0') != std::string_view::npos;
}

[[nodiscard]] bool isRelativeTraversalPath(std::string_view path) noexcept {
    if (path == ".." || path.starts_with("../") || path.starts_with("..\\")) {
        return true;
    }
    // Check relative path segments containing /.. or \.. when path is not rooted
    const bool isAbsolutePosix = !path.empty() && path.front() == '/';
    const bool isAbsoluteWin =
        path.size() >= 3 &&
        ((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) &&
        path[1] == ':' && (path[2] == '\\' || path[2] == '/');
    const bool isUnc = path.starts_with("\\\\");

    if (!isAbsolutePosix && !isAbsoluteWin && !isUnc) {
        if (path.find("/../") != std::string_view::npos ||
            path.find("\\..\\") != std::string_view::npos ||
            path.ends_with("/..") || path.ends_with("\\..")) {
            return true;
        }
    }
    return false;
}

} // namespace

errors::Result<Playlist> Playlist::create(Playlist candidate) {
    if (candidate.id.empty() || candidate.id.size() > PlaylistLimits::kMaxIdLength ||
        hasNul(candidate.id)) {
        return errors::Result<Playlist>::err(errors::makeError(
            errors::ErrorCode::ConfigurationInvalid,
            "error.playlist.invalid_id",
            "playlist id is empty, too long, or contains NUL"
        ));
    }
    if (candidate.name.empty() || candidate.name.size() > PlaylistLimits::kMaxNameLength ||
        hasNul(candidate.name)) {
        return errors::Result<Playlist>::err(errors::makeError(
            errors::ErrorCode::ConfigurationInvalid,
            "error.playlist.invalid_name",
            "playlist name is empty, too long, or contains NUL"
        ));
    }
    if (candidate.createdAtEpochMs < 0 || candidate.modifiedAtEpochMs < 0) {
        return errors::Result<Playlist>::err(errors::makeError(
            errors::ErrorCode::ConfigurationInvalid,
            "error.playlist.invalid_timestamp",
            "playlist timestamps cannot be negative"
        ));
    }
    if (candidate.entries.size() > PlaylistLimits::kMaxEntries) {
        return errors::Result<Playlist>::err(errors::makeError(
            errors::ErrorCode::ConfigurationInvalid,
            "error.playlist.too_many_entries",
            "playlist entry count exceeds maximum limit"
        ));
    }

    for (const auto& entry : candidate.entries) {
        if (entry.item.id().size() > PlaylistLimits::kMaxIdLength) {
            return errors::Result<Playlist>::err(errors::makeError(
                errors::ErrorCode::ConfigurationInvalid,
                "error.playlist.entry_id_too_long",
                "playlist entry id exceeds maximum length"
            ));
        }
        if (entry.item.displayTitle().size() > PlaylistLimits::kMaxTitleLength) {
            return errors::Result<Playlist>::err(errors::makeError(
                errors::ErrorCode::ConfigurationInvalid,
                "error.playlist.entry_title_too_long",
                "playlist entry title exceeds maximum length"
            ));
        }
        const auto rawLoc = entry.item.locator().rawString();
        if (rawLoc.size() > PlaylistLimits::kMaxLocatorLength) {
            return errors::Result<Playlist>::err(errors::makeError(
                errors::ErrorCode::ConfigurationInvalid,
                "error.playlist.locator_too_long",
                "playlist entry locator exceeds maximum length"
            ));
        }
        if (entry.item.locator().isLocalPath() && isRelativeTraversalPath(rawLoc)) {
            return errors::Result<Playlist>::err(errors::makeError(
                errors::ErrorCode::ConfigurationInvalid,
                "error.playlist.path_traversal",
                "relative path traversal is not permitted in playlist locators"
            ));
        }
    }

    return errors::Result<Playlist>::ok(std::move(candidate));
}

} // namespace aurora::domain::playlist
