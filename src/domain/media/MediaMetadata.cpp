#include "aurora/domain/media/MediaMetadata.hpp"

#include <utility>

namespace aurora::domain::media {

namespace {

[[nodiscard]] bool hasNul(const std::optional<std::string>& value) noexcept {
    return value.has_value() && value->find('\0') != std::string::npos;
}

} // namespace

errors::Result<MediaMetadata> MediaMetadata::create(MediaMetadata candidate) {
    if (hasNul(candidate.title) || hasNul(candidate.artist) || hasNul(candidate.album) ||
        hasNul(candidate.container)) {
        return errors::Result<MediaMetadata>::err(errors::makeError(
            errors::ErrorCode::ConfigurationInvalid,
            "error.media.invalid_metadata",
            "MediaMetadata string field contains embedded NUL"
        ));
    }
    if (candidate.duration.has_value() && candidate.duration->count() < 0) {
        return errors::Result<MediaMetadata>::err(errors::makeError(
            errors::ErrorCode::ConfigurationInvalid,
            "error.media.invalid_duration",
            "MediaMetadata duration cannot be negative"
        ));
    }
    for (const auto& chapter : candidate.chapters) {
        if (chapter.title.find('\0') != std::string::npos || chapter.startTime.count() < 0) {
            return errors::Result<MediaMetadata>::err(errors::makeError(
                errors::ErrorCode::ConfigurationInvalid,
                "error.media.invalid_chapter",
                "MediaMetadata chapter contains invalid title or negative startTime"
            ));
        }
    }
    return errors::Result<MediaMetadata>::ok(std::move(candidate));
}

} // namespace aurora::domain::media
