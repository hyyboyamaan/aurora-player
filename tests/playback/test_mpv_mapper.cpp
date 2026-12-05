#include "MpvEventMapper.hpp"
#include "aurora/domain/logging/LogSinks.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <string>
#include <vector>

using namespace aurora::domain::errors;
using namespace aurora::domain::logging;
using namespace aurora::domain::playback;
using namespace aurora::playback;
using namespace aurora::playback::mpv;
using namespace std::chrono_literals;

TEST_CASE("MpvEventMapper translates lifecycle, property, and EOF events", "[playback][mpv_mapper]") {
    InMemoryLogger logger(LogLevel::Debug);
    MpvMapperContext ctx{.currentState = PlaybackState::Idle, .knownDuration = 60000ms};

    // StartFile
    {
        const auto evs = mapMpvEvent(MpvEventSnapshot{.type = MpvRawEventType::StartFile}, ctx, logger);
        REQUIRE(evs.size() == 1);
        REQUIRE(std::get<events::StateChanged>(evs[0]).current == PlaybackState::Loading);
    }

    // FileLoaded
    {
        ctx.currentState = PlaybackState::Loading;
        const auto evs = mapMpvEvent(MpvEventSnapshot{.type = MpvRawEventType::FileLoaded}, ctx, logger);
        REQUIRE(evs.size() == 1);
        REQUIRE(std::get<events::StateChanged>(evs[0]).current == PlaybackState::Playing);
    }

    // PlaybackRestart from Buffering
    {
        ctx.currentState = PlaybackState::Buffering;
        const auto evs = mapMpvEvent(MpvEventSnapshot{.type = MpvRawEventType::PlaybackRestart}, ctx, logger);
        REQUIRE(evs.size() == 2);
        REQUIRE_FALSE(std::get<events::BufferingChanged>(evs[0]).buffering);
        REQUIRE(std::get<events::StateChanged>(evs[1]).current == PlaybackState::Playing);
    }

    // PropertyChange: time-pos, duration, pause, paused-for-cache, custom
    {
        ctx.currentState = PlaybackState::Playing;
        const auto posEvs = mapMpvEvent(
            MpvEventSnapshot{
                .type = MpvRawEventType::PropertyChange,
                .propertyName = "time-pos",
                .propertyValue = PropertyValue{12.5},
            },
            ctx,
            logger
        );
        REQUIRE(posEvs.size() == 1);
        REQUIRE(std::get<events::PositionChanged>(posEvs[0]).position.position == 12500ms);

        const auto durEvs = mapMpvEvent(
            MpvEventSnapshot{
                .type = MpvRawEventType::PropertyChange,
                .propertyName = "duration",
                .propertyValue = PropertyValue{90.0},
            },
            ctx,
            logger
        );
        REQUIRE(durEvs.size() == 1);
        REQUIRE(std::get<events::DurationChanged>(durEvs[0]).duration == 90000ms);

        const auto pauseEvs = mapMpvEvent(
            MpvEventSnapshot{
                .type = MpvRawEventType::PropertyChange,
                .propertyName = "pause",
                .propertyValue = PropertyValue{true},
            },
            ctx,
            logger
        );
        REQUIRE(pauseEvs.size() == 1);
        REQUIRE(std::get<events::StateChanged>(pauseEvs[0]).current == PlaybackState::Paused);
    }

    // EndFile: Eof, Stop, Redirect
    {
        ctx.currentState = PlaybackState::Playing;
        const auto eofEvs = mapMpvEvent(
            MpvEventSnapshot{.type = MpvRawEventType::EndFile, .endFileReason = MpvEndFileReason::Eof},
            ctx,
            logger
        );
        REQUIRE(eofEvs.size() == 2);
        REQUIRE(std::get<events::EndOfFile>(eofEvs[0]).reason == EndOfFileReason::Natural);
        REQUIRE(std::get<events::StateChanged>(eofEvs[1]).current == PlaybackState::Ended);

        const auto stopEvs = mapMpvEvent(
            MpvEventSnapshot{.type = MpvRawEventType::EndFile, .endFileReason = MpvEndFileReason::Stop},
            ctx,
            logger
        );
        REQUIRE(stopEvs.size() == 2);
        REQUIRE(std::get<events::EndOfFile>(stopEvs[0]).reason == EndOfFileReason::Stopped);
        REQUIRE(std::get<events::StateChanged>(stopEvs[1]).current == PlaybackState::Idle);
    }
}

TEST_CASE("MpvEventMapper maps EndFile error reasons with redacted diagnostics", "[playback][mpv_mapper]") {
    NullLogger logger;
    MpvMapperContext ctx{.currentState = PlaybackState::Loading};

    struct Case {
        MpvEndFileErrorKind kind;
        ErrorCode expectedCode;
        bool expectedRetryable;
    };

    const std::vector<Case> cases{
        {MpvEndFileErrorKind::UnsupportedFormat, ErrorCode::FileUnsupportedFormat, false},
        {MpvEndFileErrorKind::NotFound, ErrorCode::FileNotFound, false},
        {MpvEndFileErrorKind::PermissionDenied, ErrorCode::FilePermissionDenied, false},
        {MpvEndFileErrorKind::Network, ErrorCode::NetworkUnreachable, true},
        {MpvEndFileErrorKind::DecodeFailure, ErrorCode::PlaybackDecoderError, false},
        {MpvEndFileErrorKind::Generic, ErrorCode::PlaybackOpenFailed, false},
    };

    for (const auto& c : cases) {
        const auto evs = mapMpvEvent(
            MpvEventSnapshot{
                .type = MpvRawEventType::EndFile,
                .endFileReason = MpvEndFileReason::Error,
                .endFileErrorKind = c.kind,
                .errorDetail = R"(failed on C:\Users\alice\secret.mkv)",
            },
            ctx,
            logger
        );
        REQUIRE(evs.size() == 3);
        const auto& errEv = std::get<events::Error>(evs[2]).error;
        REQUIRE(errEv.error.code == c.expectedCode);
        REQUIRE(errEv.error.retryable == c.expectedRetryable);
        REQUIRE(errEv.error.diagnosticDetail.find("alice") == std::string::npos);
        REQUIRE(errEv.error.diagnosticDetail.find("<redacted-path>") != std::string::npos);
    }
}

TEST_CASE("MpvEventMapper ignores unknown/malformed events safely with debug log", "[playback][mpv_mapper]") {
    InMemoryLogger logger(LogLevel::Debug);
    MpvMapperContext ctx{};

    REQUIRE(mapMpvEvent(MpvEventSnapshot{.type = MpvRawEventType::Unknown}, ctx, logger).empty());
    REQUIRE(mapMpvEvent(
                MpvEventSnapshot{.type = MpvRawEventType::PropertyChange, .propertyName = ""},
                ctx,
                logger
            )
                .empty());
    REQUIRE(mapMpvEvent(
                MpvEventSnapshot{
                    .type = MpvRawEventType::PropertyChange,
                    .propertyName = "time-pos",
                    .propertyValue = PropertyValue{std::string("not-a-double")},
                },
                ctx,
                logger
            )
                .empty());
    REQUIRE(mapMpvEvent(
                MpvEventSnapshot{.type = MpvRawEventType::ClientMessage, .clientArgs = {}},
                ctx,
                logger
            )
                .empty());

    REQUIRE(logger.records().size() == 4);
}
