#include "aurora/domain/media/MediaItem.hpp"

#include <utility>

namespace aurora::domain::media {

errors::Result<MediaItem> MediaItem::create(std::string id, MediaLocator locator,
                                            std::string displayTitle,
                                            std::optional<std::chrono::milliseconds> duration) {
    if (id.empty() || id.find('\0') != std::string::npos) {
        return errors::Result<MediaItem>::err(
            errors::makeError(errors::ErrorCode::ConfigurationInvalid, "error.media.invalid_id",
                              "MediaItem id must be non-empty and NUL-free"));
    }
    if (displayTitle.find('\0') != std::string::npos) {
        return errors::Result<MediaItem>::err(
            errors::makeError(errors::ErrorCode::ConfigurationInvalid, "error.media.invalid_title",
                              "MediaItem displayTitle contains embedded NUL"));
    }
    if (duration.has_value() && duration->count() < 0) {
        return errors::Result<MediaItem>::err(errors::makeError(
            errors::ErrorCode::ConfigurationInvalid, "error.media.invalid_duration",
            "MediaItem duration cannot be negative"));
    }
    return errors::Result<MediaItem>::ok(
        MediaItem(std::move(id), std::move(locator), std::move(displayTitle), duration));
}

} // namespace aurora::domain::media
