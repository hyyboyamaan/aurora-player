#pragma once

// Domain media models must remain pure C++20 (no Qt, libmpv, or OS platform headers)
// so domain invariants are engine-agnostic and headlessly testable across all targets.

#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/media/MediaLocator.hpp"

#include <chrono>
#include <optional>
#include <string>

namespace aurora::domain::media {

class MediaItem {
public:
    [[nodiscard]] static errors::Result<MediaItem> create(
        std::string id,
        MediaLocator locator,
        std::string displayTitle,
        std::optional<std::chrono::milliseconds> duration = std::nullopt
    );

    [[nodiscard]] const std::string& id() const noexcept { return id_; }
    [[nodiscard]] const MediaLocator& locator() const noexcept { return locator_; }
    [[nodiscard]] const std::string& displayTitle() const noexcept { return displayTitle_; }
    [[nodiscard]] std::optional<std::chrono::milliseconds> duration() const noexcept {
        return duration_;
    }

    bool operator==(const MediaItem&) const = default;

private:
    MediaItem(
        std::string id,
        MediaLocator locator,
        std::string displayTitle,
        std::optional<std::chrono::milliseconds> duration
    )
        : id_(std::move(id)),
          locator_(std::move(locator)),
          displayTitle_(std::move(displayTitle)),
          duration_(duration) {}

    std::string id_;
    MediaLocator locator_;
    std::string displayTitle_;
    std::optional<std::chrono::milliseconds> duration_;
};

} // namespace aurora::domain::media
