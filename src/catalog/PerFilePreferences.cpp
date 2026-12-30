#include "aurora/catalog/PerFilePreferences.hpp"

#include <utility>

namespace aurora::catalog {

namespace {

void mergeInto(PlaybackPreferences& dst, const PlaybackPreferences& src) {
    if (src.speed) {
        dst.speed = src.speed;
    }
    if (src.volumePercent) {
        dst.volumePercent = src.volumePercent;
    }
    if (src.audioTrack) {
        dst.audioTrack = src.audioTrack;
    }
    if (src.subtitleTrack) {
        dst.subtitleTrack = src.subtitleTrack;
    }
    if (src.subtitleDelayMs) {
        dst.subtitleDelayMs = src.subtitleDelayMs;
    }
    if (src.audioDelayMs) {
        dst.audioDelayMs = src.audioDelayMs;
    }
    if (src.aspectMode) {
        dst.aspectMode = src.aspectMode;
    }
}

} // namespace

PlaybackPreferences
resolveEffectivePreferences(const PlaybackPreferences& defaults,
                            const std::optional<PlaybackPreferences>& showPrefs,
                            const std::optional<PlaybackPreferences>& perFilePrefs) {
    PlaybackPreferences effective = defaults;
    if (showPrefs) {
        mergeInto(effective, *showPrefs);
    }
    if (perFilePrefs) {
        mergeInto(effective, *perFilePrefs);
    }
    return effective;
}

std::optional<int> matchTrackStreamId(const std::vector<TrackDescriptor>& tracks,
                                      const TrackMatcher& matcher) {
    if (!matcher.language.empty() && !matcher.title.empty()) {
        for (const auto& t : tracks) {
            if (t.language == matcher.language && t.title == matcher.title) {
                return t.streamId;
            }
        }
    }
    if (!matcher.language.empty()) {
        std::size_t seen = 0;
        for (const auto& t : tracks) {
            if (t.language == matcher.language) {
                if (seen == matcher.fallbackOccurrence) {
                    return t.streamId;
                }
                ++seen;
            }
        }
        for (const auto& t : tracks) {
            if (t.language == matcher.language) {
                return t.streamId;
            }
        }
    }
    return std::nullopt;
}

void PerFilePreferencesStore::savePerFile(std::string_view itemIdentity, std::string_view folderKey,
                                          const PlaybackPreferences& prefs) {
    if (!historyEnabled_ || prefs.isEmpty()) {
        return;
    }
    entries_.insert_or_assign(std::string(itemIdentity), Record{std::string(folderKey), prefs});
}

std::optional<PlaybackPreferences>
PerFilePreferencesStore::loadPerFile(std::string_view itemIdentity) const {
    const auto it = entries_.find(std::string(itemIdentity));
    if (it == entries_.end()) {
        return std::nullopt;
    }
    return it->second.prefs;
}

void PerFilePreferencesStore::clearItem(std::string_view itemIdentity) {
    entries_.erase(std::string(itemIdentity));
}

void PerFilePreferencesStore::clearFolder(std::string_view folderKey) {
    for (auto it = entries_.begin(); it != entries_.end();) {
        if (it->second.folderKey == folderKey) {
            it = entries_.erase(it);
        } else {
            ++it;
        }
    }
}

void PerFilePreferencesStore::clearAll() {
    entries_.clear();
}

} // namespace aurora::catalog
