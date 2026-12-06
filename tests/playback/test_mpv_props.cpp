#include "MpvPropertyTable.hpp"
#include "aurora/domain/logging/LogSinks.hpp"

#include <catch2/catch_test_macros.hpp>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace aurora::domain::logging;
using namespace aurora::domain::playback;
using namespace aurora::playback::mpv;

namespace {

class FakePropertyBackend final : public IMpvPropertyBackend {
  public:
    std::set<std::string> unsupportedProps{};
    std::vector<std::uint64_t> activeObservations{};
    std::vector<std::uint64_t> unobservedIds{};
    bool shutDown{false};
    bool observedAfterShutdown{false};

    bool probeProperty(std::string_view name, MpvPropertyFormat) override {
        return unsupportedProps.find(std::string(name)) == unsupportedProps.end();
    }

    bool observeProperty(std::uint64_t replyUserdata, std::string_view,
                         MpvPropertyFormat) override {
        if (shutDown) {
            observedAfterShutdown = true;
            return false;
        }
        activeObservations.push_back(replyUserdata);
        return true;
    }

    void unobserveByUserdata(std::uint64_t replyUserdata) override {
        unobservedIds.push_back(replyUserdata);
    }

    bool setPropertyInt64(std::string_view name, std::int64_t value) override {
        intProps[std::string(name)] = value;
        return true;
    }

    bool setPropertyString(std::string_view name, std::string_view value) override {
        stringProps[std::string(name)] = std::string(value);
        return true;
    }

    bool executeCommandArgs(const std::vector<std::string>& args) override {
        commands.push_back(args);
        return true;
    }

    std::map<std::string, std::int64_t> intProps{};
    std::map<std::string, std::string> stringProps{};
    std::vector<std::vector<std::string>> commands{};
};

} // namespace

TEST_CASE("MpvObservationSession probes properties, derives capabilities, and tears down cleanly",
          "[playback][mpv_props]") {
    FakePropertyBackend backend;
    backend.unsupportedProps.insert("hwdec-current");
    backend.unsupportedProps.insert("audio-device");

    InMemoryLogger logger(LogLevel::Warn);
    MpvObservationSession session;

    const auto caps = session.begin(backend, logger);
    REQUIRE(session.isActive());
    REQUIRE(caps.has(PlaybackCapability::Seek));
    REQUIRE(caps.has(PlaybackCapability::Speed));
    REQUIRE(caps.has(PlaybackCapability::AudioTrackSelect));
    REQUIRE(caps.has(PlaybackCapability::SubtitleTrackSelect));
    // Unsupported properties must mark capabilities false instead of failing
    REQUIRE_FALSE(caps.has(PlaybackCapability::HardwareDecode));
    REQUIRE_FALSE(caps.has(PlaybackCapability::AudioDeviceSelect));
    REQUIRE(logger.records().size() == 2);

    const std::size_t obsCount = session.observedIds().size();
    REQUIRE(obsCount == kObservedProperties.size() - 2);

    session.end(backend);
    backend.shutDown = true;
    REQUIRE_FALSE(session.isActive());
    REQUIRE(backend.unobservedIds.size() == obsCount);

    // Calling begin() after end() must not observe after shutdown
    const auto postShutdownCaps = session.begin(backend, logger);
    REQUIRE(postShutdownCaps == PlaybackCapabilities::none());
    REQUIRE_FALSE(backend.observedAfterShutdown);
}

TEST_CASE("parseTrackListNodes handles valid, malformed, missing-key, and oversized lists safely",
          "[playback][mpv_props]") {
    InMemoryLogger logger(LogLevel::Debug);

    std::vector<MpvNodeTrack> nodes;
    // Valid video
    nodes.push_back(MpvNodeTrack{
        .id = 1,
        .type = "video",
        .title = "Main Video",
        .codec = "h264",
        .isDefault = true,
        .isSelected = true,
    });
    // Malformed: missing id
    nodes.push_back(MpvNodeTrack{.id = std::nullopt, .type = "audio"});
    // Malformed: unknown type
    nodes.push_back(MpvNodeTrack{.id = 99, .type = "data"});
    // Valid subtitle with minimal keys
    nodes.push_back(
        MpvNodeTrack{.id = 2, .type = "sub", .lang = "jpn", .isForced = true, .isExternal = true});

    const auto parsed = parseTrackListNodes(nodes, logger);
    REQUIRE(parsed.size() == 2);
    REQUIRE(parsed[0].kind == TrackKind::Video);
    REQUIRE(parsed[0].isDefault);
    REQUIRE(parsed[1].kind == TrackKind::Subtitle);
    REQUIRE(parsed[1].language == "jpn");
    REQUIRE(parsed[1].isForced);
    REQUIRE(parsed[1].isExternal);

    // Oversized list capped at kMaxTrackListEntries
    std::vector<MpvNodeTrack> huge(kMaxTrackListEntries + 50,
                                   MpvNodeTrack{.id = 1, .type = "audio"});
    const auto capped = parseTrackListNodes(huge, logger);
    REQUIRE(capped.size() == kMaxTrackListEntries);
}

TEST_CASE("Track selection maps to mpv aid/sid/vid properties via fake property backend",
          "[playback][mpv_props][tracks]") {
    FakePropertyBackend backend;

    REQUIRE(applyMpvTrackSelection(backend, TrackKind::Audio, 3));
    REQUIRE(backend.intProps["aid"] == 3);

    REQUIRE(applyMpvTrackSelection(backend, TrackKind::Subtitle, 7));
    REQUIRE(backend.intProps["sid"] == 7);

    REQUIRE(applyMpvTrackSelection(backend, TrackKind::Video, 1));
    REQUIRE(backend.intProps["vid"] == 1);

    REQUIRE(applyMpvTrackSelection(backend, TrackKind::Subtitle, std::nullopt));
    REQUIRE(backend.stringProps["sid"] == "no");

    REQUIRE(applyMpvTrackSelection(backend, TrackKind::Audio, std::nullopt));
    REQUIRE(backend.stringProps["aid"] == "no");
}

TEST_CASE("External subtitle maps to discrete mpv sub-add argv command",
          "[playback][mpv_props][ext_subs]") {
    FakePropertyBackend backend;

    REQUIRE(applyMpvSubAdd(backend, "/subs/movie with spaces; --flag.srt", true));
    REQUIRE(backend.commands.size() == 1);
    REQUIRE(backend.commands[0] == std::vector<std::string>{
                                       "sub-add",
                                       "/subs/movie with spaces; --flag.srt",
                                       "select",
                                   });

    REQUIRE(applyMpvSubAdd(backend, "/subs/auto.ass", false));
    REQUIRE(backend.commands.size() == 2);
    REQUIRE(backend.commands[1] == std::vector<std::string>{
                                       "sub-add",
                                       "/subs/auto.ass",
                                       "auto",
                                   });

    REQUIRE_FALSE(applyMpvSubAdd(backend, "", true));
}
