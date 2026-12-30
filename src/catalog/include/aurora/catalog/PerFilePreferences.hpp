#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace aurora::catalog {

struct TrackDescriptor final {
    int streamId{0};
    std::string language;
    std::string title;
};

struct TrackMatcher final {
    std::string language;
    std::string title;
    std::size_t fallbackOccurrence{0};
};

struct PlaybackPreferences final {
    std::optional<double> speed;
    std::optional<int> volumePercent;
    std::optional<TrackMatcher> audioTrack;
    std::optional<TrackMatcher> subtitleTrack;
    std::optional<std::int64_t> subtitleDelayMs;
    std::optional<std::int64_t> audioDelayMs;
    std::optional<std::string> aspectMode;

    [[nodiscard]] bool isEmpty() const noexcept {
        return !speed && !volumePercent && !audioTrack && !subtitleTrack && !subtitleDelayMs &&
               !audioDelayMs && !aspectMode;
    }
};

[[nodiscard]] PlaybackPreferences
resolveEffectivePreferences(const PlaybackPreferences& defaults,
                            const std::optional<PlaybackPreferences>& showPrefs,
                            const std::optional<PlaybackPreferences>& perFilePrefs);

[[nodiscard]] std::optional<int> matchTrackStreamId(const std::vector<TrackDescriptor>& tracks,
                                                    const TrackMatcher& matcher);

class PerFilePreferencesStore final {
  public:
    void setHistoryEnabled(bool enabled) noexcept {
        historyEnabled_ = enabled;
    }
    [[nodiscard]] bool historyEnabled() const noexcept {
        return historyEnabled_;
    }

    void savePerFile(std::string_view itemIdentity, std::string_view folderKey,
                     const PlaybackPreferences& prefs);
    [[nodiscard]] std::optional<PlaybackPreferences>
    loadPerFile(std::string_view itemIdentity) const;

    void clearItem(std::string_view itemIdentity);
    void clearFolder(std::string_view folderKey);
    void clearAll();
    [[nodiscard]] std::size_t size() const noexcept {
        return entries_.size();
    }

  private:
    struct Record final {
        std::string folderKey;
        PlaybackPreferences prefs;
    };

    bool historyEnabled_{true};
    std::unordered_map<std::string, Record> entries_;
};

} // namespace aurora::catalog
