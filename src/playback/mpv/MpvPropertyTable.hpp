#pragma once

#include "aurora/domain/logging/ILogger.hpp"
#include "aurora/domain/playback/ChapterInfo.hpp"
#include "aurora/domain/playback/PlaybackCapabilities.hpp"
#include "aurora/domain/playback/TrackInfo.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace aurora::playback::mpv {

enum class MpvPropertyFormat : std::uint8_t {
    Double = 0,
    Flag = 1,
    Int64 = 2,
    String = 3,
    Node = 4,
};

enum class MpvCoalescingPolicy : std::uint8_t {
    CoalesceDropOldest = 0,
    NeverDrop = 1,
};

struct ObservedPropertySpec {
    std::uint64_t replyUserdata;
    std::string_view name;
    MpvPropertyFormat format;
    MpvCoalescingPolicy coalescing;
    std::optional<domain::playback::PlaybackCapability> capability;
};

inline constexpr std::array<ObservedPropertySpec, 13> kObservedProperties = {{
    {1, "time-pos", MpvPropertyFormat::Double, MpvCoalescingPolicy::CoalesceDropOldest,
     domain::playback::PlaybackCapability::Seek},
    {2, "duration", MpvPropertyFormat::Double, MpvCoalescingPolicy::NeverDrop,
     domain::playback::PlaybackCapability::Seek},
    {3, "pause", MpvPropertyFormat::Flag, MpvCoalescingPolicy::NeverDrop, std::nullopt},
    {4, "core-idle", MpvPropertyFormat::Flag, MpvCoalescingPolicy::NeverDrop, std::nullopt},
    {5, "paused-for-cache", MpvPropertyFormat::Flag, MpvCoalescingPolicy::NeverDrop, std::nullopt},
    {6, "volume", MpvPropertyFormat::Double, MpvCoalescingPolicy::CoalesceDropOldest, std::nullopt},
    {7, "mute", MpvPropertyFormat::Flag, MpvCoalescingPolicy::NeverDrop, std::nullopt},
    {8, "speed", MpvPropertyFormat::Double, MpvCoalescingPolicy::NeverDrop,
     domain::playback::PlaybackCapability::Speed},
    {9, "track-list", MpvPropertyFormat::Node, MpvCoalescingPolicy::NeverDrop,
     domain::playback::PlaybackCapability::AudioTrackSelect},
    {10, "chapter-list", MpvPropertyFormat::Node, MpvCoalescingPolicy::NeverDrop, std::nullopt},
    {11, "eof-reached", MpvPropertyFormat::Flag, MpvCoalescingPolicy::NeverDrop, std::nullopt},
    {12, "audio-device", MpvPropertyFormat::String, MpvCoalescingPolicy::NeverDrop,
     domain::playback::PlaybackCapability::AudioDeviceSelect},
    {13, "hwdec-current", MpvPropertyFormat::String, MpvCoalescingPolicy::NeverDrop,
     domain::playback::PlaybackCapability::HardwareDecode},
}};

class IMpvPropertyBackend {
  public:
    virtual ~IMpvPropertyBackend() = default;

    [[nodiscard]] virtual bool probeProperty(std::string_view name, MpvPropertyFormat format) = 0;
    virtual bool observeProperty(std::uint64_t replyUserdata, std::string_view name,
                                 MpvPropertyFormat format) = 0;
    virtual void unobserveByUserdata(std::uint64_t replyUserdata) = 0;
    virtual bool setPropertyInt64(std::string_view /*name*/, std::int64_t /*value*/) {
        return false;
    }
    virtual bool setPropertyString(std::string_view /*name*/, std::string_view /*value*/) {
        return false;
    }
    virtual bool executeCommandArgs(const std::vector<std::string>& /*args*/) {
        return false;
    }
};

struct MpvNodeTrack {
    std::optional<std::int64_t> id{};
    std::optional<std::string> type{}; // "video", "audio", "sub"
    std::optional<std::string> lang{};
    std::optional<std::string> title{};
    std::optional<std::string> codec{};
    std::optional<bool> isDefault{};
    std::optional<bool> isForced{};
    std::optional<bool> isExternal{};
    std::optional<bool> isSelected{};
};

inline constexpr std::size_t kMaxTrackListEntries = 256;
inline constexpr std::size_t kMaxChapterListEntries = 512;

struct MpvNodeChapter {
    std::optional<std::string> title{};
    std::optional<double> timeSec{};
};

class MpvObservationSession final {
  public:
    MpvObservationSession() = default;

    /// Probes all kObservedProperties, derives capabilities, and starts observing
    /// supported properties. Never throws; logs unsupported properties.
    domain::playback::PlaybackCapabilities begin(IMpvPropertyBackend& backend,
                                                 domain::logging::ILogger& logger);

    void end(IMpvPropertyBackend& backend) noexcept;

    [[nodiscard]] bool isActive() const noexcept {
        return active_;
    }
    [[nodiscard]] const std::vector<std::uint64_t>& observedIds() const noexcept {
        return observedIds_;
    }

  private:
    bool active_{false};
    bool shutDown_{false};
    std::vector<std::uint64_t> observedIds_{};
};

[[nodiscard]] std::vector<domain::playback::TrackInfo>
parseTrackListNodes(const std::vector<MpvNodeTrack>& nodes, domain::logging::ILogger& logger);

[[nodiscard]] std::vector<domain::playback::ChapterInfo>
parseChapterListNodes(const std::vector<MpvNodeChapter>& nodes, domain::logging::ILogger& logger);

struct MpvTrackPropertyAssignment {
    std::string_view propertyName{};
    std::variant<std::int64_t, std::string> value{};
};

/// Maps TrackKind + optional id to mpv's aid/sid/vid property name and value ("no" when off).
[[nodiscard]] MpvTrackPropertyAssignment
mapTrackSelectionToMpvProperty(domain::playback::TrackKind kind,
                               std::optional<std::int64_t> trackId) noexcept;

bool applyMpvTrackSelection(IMpvPropertyBackend& backend, domain::playback::TrackKind kind,
                            std::optional<std::int64_t> trackId);

/// Builds discrete argv items for mpv's `sub-add` command (never string-concatenated).
[[nodiscard]] std::vector<std::string> buildMpvSubAddCommand(std::string_view path, bool selectNow);

bool applyMpvSubAdd(IMpvPropertyBackend& backend, std::string_view path, bool selectNow);

} // namespace aurora::playback::mpv
