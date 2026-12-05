#pragma once

#include "aurora/domain/errors/Error.hpp"
#include "aurora/domain/media/MediaLocator.hpp"

#include <optional>
#include <sstream>
#include <string>

namespace aurora::domain::playback {

struct PlaybackError {
    errors::Error error{};
    std::optional<std::string> mediaItemId{};
    std::optional<media::LocatorKind> locatorKind{};

    [[nodiscard]] std::string format(bool includeRawDiagnostics = false) const {
        std::ostringstream oss;
        oss << error.format(includeRawDiagnostics);
        if (mediaItemId.has_value() && !mediaItemId->empty()) {
            oss << " media_id=" << *mediaItemId;
        }
        if (locatorKind.has_value()) {
            oss << " locator_kind=";
            switch (*locatorKind) {
            case media::LocatorKind::LocalPath:
                oss << "LocalPath";
                break;
            case media::LocatorKind::ContentUri:
                oss << "ContentUri";
                break;
            case media::LocatorKind::NetworkUrl:
                oss << "NetworkUrl";
                break;
            }
        }
        return oss.str();
    }
};

} // namespace aurora::domain::playback
