#include "MpvPropertyTable.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace aurora::playback::mpv {

using namespace aurora::domain::logging;
using namespace aurora::domain::playback;

PlaybackCapabilities MpvObservationSession::begin(IMpvPropertyBackend& backend, ILogger& logger) {
    if (shutDown_ || active_) {
        return PlaybackCapabilities::none();
    }

    PlaybackCapabilities caps = PlaybackCapabilities::none();
    caps.set(PlaybackCapability::FrameStep, true);
    caps.set(PlaybackCapability::SubtitleDelay, true);
    caps.set(PlaybackCapability::ExternalSubtitles, true);

    bool trackListOk = false;
    bool seekOk = true;

    for (const auto& spec : kObservedProperties) {
        const bool supported = backend.probeProperty(spec.name, spec.format);
        if (!supported) {
            AURORA_LOG_WARN(logger, "mpv.props",
                            "observed property unsupported; disabling capability",
                            makeField("property", spec.name));
            if (spec.capability == PlaybackCapability::Seek) {
                seekOk = false;
            }
            continue;
        }

        if (backend.observeProperty(spec.replyUserdata, spec.name, spec.format)) {
            observedIds_.push_back(spec.replyUserdata);
        }

        if (spec.capability.has_value()) {
            caps.set(*spec.capability, true);
            if (*spec.capability == PlaybackCapability::AudioTrackSelect) {
                trackListOk = true;
            }
        }
    }

    caps.set(PlaybackCapability::Seek, seekOk);
    caps.set(PlaybackCapability::SubtitleTrackSelect, trackListOk);
    active_ = true;
    return caps;
}

void MpvObservationSession::end(IMpvPropertyBackend& backend) noexcept {
    shutDown_ = true;
    if (!active_) {
        return;
    }
    for (const auto id : observedIds_) {
        backend.unobserveByUserdata(id);
    }
    observedIds_.clear();
    active_ = false;
}

std::vector<TrackInfo> parseTrackListNodes(const std::vector<MpvNodeTrack>& nodes,
                                           ILogger& logger) {
    std::vector<TrackInfo> tracks;
    const std::size_t count = std::min(nodes.size(), kMaxTrackListEntries);
    if (nodes.size() > kMaxTrackListEntries) {
        AURORA_LOG_WARN(logger, "mpv.props", "track-list exceeded maximum cap; truncating",
                        makeField("raw_count", nodes.size()),
                        makeField("cap", kMaxTrackListEntries));
    }

    tracks.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const auto& node = nodes[i];
        if (!node.id.has_value() || !node.type.has_value()) {
            AURORA_LOG_DEBUG(logger, "mpv.props",
                             "skipping malformed track node missing id or type");
            continue;
        }

        TrackKind kind = TrackKind::Audio;
        if (*node.type == "video") {
            kind = TrackKind::Video;
        } else if (*node.type == "audio") {
            kind = TrackKind::Audio;
        } else if (*node.type == "sub") {
            kind = TrackKind::Subtitle;
        } else {
            AURORA_LOG_DEBUG(logger, "mpv.props", "skipping track node with unknown type",
                             makeField("type", *node.type));
            continue;
        }

        tracks.push_back(TrackInfo{
            .id = *node.id,
            .kind = kind,
            .language = node.lang,
            .title = node.title,
            .codec = node.codec,
            .isDefault = node.isDefault.value_or(false),
            .isForced = node.isForced.value_or(false),
            .isExternal = node.isExternal.value_or(false),
            .isSelected = node.isSelected.value_or(false),
        });
    }

    return tracks;
}

MpvTrackPropertyAssignment
mapTrackSelectionToMpvProperty(domain::playback::TrackKind kind,
                               std::optional<std::int64_t> trackId) noexcept {
    std::string_view prop = "aid";
    switch (kind) {
    case domain::playback::TrackKind::Video:
        prop = "vid";
        break;
    case domain::playback::TrackKind::Audio:
        prop = "aid";
        break;
    case domain::playback::TrackKind::Subtitle:
        prop = "sid";
        break;
    }

    if (trackId.has_value()) {
        return MpvTrackPropertyAssignment{prop, *trackId};
    }
    return MpvTrackPropertyAssignment{prop, std::string("no")};
}

bool applyMpvTrackSelection(IMpvPropertyBackend& backend, domain::playback::TrackKind kind,
                            std::optional<std::int64_t> trackId) {
    const auto mapped = mapTrackSelectionToMpvProperty(kind, trackId);
    if (const auto* idVal = std::get_if<std::int64_t>(&mapped.value)) {
        return backend.setPropertyInt64(mapped.propertyName, *idVal);
    }
    if (const auto* strVal = std::get_if<std::string>(&mapped.value)) {
        return backend.setPropertyString(mapped.propertyName, *strVal);
    }
    return false;
}

std::vector<std::string> buildMpvSubAddCommand(std::string_view path, bool selectNow) {
    return {
        "sub-add",
        std::string(path),
        selectNow ? "select" : "auto",
    };
}

bool applyMpvSubAdd(IMpvPropertyBackend& backend, std::string_view path, bool selectNow) {
    if (path.empty()) {
        return false;
    }
    return backend.executeCommandArgs(buildMpvSubAddCommand(path, selectNow));
}

std::vector<ChapterInfo> parseChapterListNodes(const std::vector<MpvNodeChapter>& nodes,
                                               ILogger& logger) {
    std::vector<ChapterInfo> chapters;
    const std::size_t count = std::min(nodes.size(), kMaxChapterListEntries);
    if (nodes.size() > kMaxChapterListEntries) {
        AURORA_LOG_WARN(logger, "mpv.props", "chapter-list exceeded maximum cap; truncating",
                        makeField("raw_count", nodes.size()),
                        makeField("cap", kMaxChapterListEntries));
    }
    chapters.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const auto& node = nodes[i];
        if (!node.timeSec.has_value() || !std::isfinite(*node.timeSec)) {
            continue;
        }
        ChapterInfo ch;
        ch.index = chapters.size();
        ch.title = node.title.value_or("");
        ch.startTime = std::chrono::milliseconds{static_cast<std::int64_t>(*node.timeSec * 1000.0)};
        chapters.push_back(std::move(ch));
    }
    return chapters;
}

} // namespace aurora::playback::mpv
