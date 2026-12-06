#include "aurora/domain/errors/Error.hpp"
#include "aurora/domain/errors/ErrorCode.hpp"
#include "aurora/domain/errors/Redaction.hpp"
#include "aurora/domain/errors/Result.hpp"

#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace aurora::domain::errors;

TEST_CASE("ErrorCode maps deterministically to all 7 ErrorCategories", "[domain][errors]") {
    REQUIRE(categoryOf(ErrorCode::FileNotFound) == ErrorCategory::File);
    REQUIRE(categoryOf(ErrorCode::PlaybackSeekFailed) == ErrorCategory::Playback);
    REQUIRE(categoryOf(ErrorCode::PlatformUnavailable) == ErrorCategory::Platform);
    REQUIRE(categoryOf(ErrorCode::PersistenceQueryFailed) == ErrorCategory::Persistence);
    REQUIRE(categoryOf(ErrorCode::ConfigurationInvalid) == ErrorCategory::Configuration);
    REQUIRE(categoryOf(ErrorCode::NetworkTimeout) == ErrorCategory::Network);
    REQUIRE(categoryOf(ErrorCode::InternalUnexpected) == ErrorCategory::Internal);

    REQUIRE(toString(ErrorCategory::File) == "File");
    REQUIRE(toString(ErrorCode::NetworkTimeout) == "NetworkTimeout");
}

TEST_CASE("Result supports ok, err, map, andThen, mapError, and valueOr", "[domain][errors]") {
    const auto okVal = Result<int>::ok(21).map([](int v) { return v * 2; }).andThen([](int v) {
        return Result<int>::ok(v + 1);
    });
    REQUIRE(okVal.isOk());
    REQUIRE(okVal.value() == 43);

    const auto errVal = Result<int>::err(makeError(ErrorCode::FileNotFound, "error.file.not_found"))
                            .map([](int v) { return v * 2; })
                            .andThen([](int v) { return Result<int>::ok(v + 1); });
    REQUIRE(errVal.isErr());
    REQUIRE(errVal.valueOr(99) == 99);
    REQUIRE(errVal.error().code == ErrorCode::FileNotFound);

    const auto mappedErr = errVal.mapError([](const Error& cause) {
        return makeError(ErrorCode::PlaybackOpenFailed, "error.playback.open_failed", "open failed",
                         false)
            .withCause(cause);
    });
    REQUIRE(mappedErr.isErr());
    REQUIRE(mappedErr.error().code == ErrorCode::PlaybackOpenFailed);
    REQUIRE(mappedErr.error().cause != nullptr);
    REQUIRE(mappedErr.error().cause->code == ErrorCode::FileNotFound);

    const auto voidOk = Result<void>::ok().andThen([]() { return Result<int>::ok(7); });
    REQUIRE(voidOk.isOk());
    REQUIRE(voidOk.value() == 7);
}

TEST_CASE("Error supports cause chaining and retryable semantics", "[domain][errors]") {
    const Error root = makeError(
        ErrorCode::NetworkTimeout, "error.network.timeout",
        "timed out fetching https://user:secret@cdn.example.com/video.mp4?token=xyz", true);
    const Error top = makeError(ErrorCode::PlaybackOpenFailed, "error.playback.open_failed",
                                "cannot open stream", true)
                          .withCause(root);

    REQUIRE(top.retryable);
    REQUIRE(top.cause != nullptr);
    REQUIRE(top.cause->retryable);
    REQUIRE(top.cause->category() == ErrorCategory::Network);
}

TEST_CASE("Default Error::format never leaks raw paths or URLs", "[domain][errors]") {
    const std::string winPath = R"(C:\Users\alice\Videos\private_movie.mkv)";
    const std::string posixPath = "/home/alice/media/secret.mp4";
    const std::string uncPath = R"(\\fileserver\private\clip.mkv)";
    const std::string secretUrl =
        "https://alice:hunter2@media.example.com/stream.m3u8?auth=secret123";

    const Error err =
        makeError(ErrorCode::FileReadFailed, "error.file.read_failed",
                  "failed win=" + winPath + " posix=" + posixPath + " unc=" + uncPath, false)
            .withCause(makeError(ErrorCode::NetworkHttpError, "error.network.http_error",
                                 "upstream url=" + secretUrl, true));

    const std::string safeFormatted = err.format();
    REQUIRE(safeFormatted.find("alice") == std::string::npos);
    REQUIRE(safeFormatted.find("private_movie.mkv") == std::string::npos);
    REQUIRE(safeFormatted.find("secret.mp4") == std::string::npos);
    REQUIRE(safeFormatted.find("fileserver") == std::string::npos);
    REQUIRE(safeFormatted.find("hunter2") == std::string::npos);
    REQUIRE(safeFormatted.find("secret123") == std::string::npos);
    REQUIRE(safeFormatted.find("<redacted-path>") != std::string::npos);
    REQUIRE(safeFormatted.find("<redacted-url>") != std::string::npos);

    // Explicit opt-in returns raw diagnostics
    const std::string rawFormatted = err.format(true);
    REQUIRE(rawFormatted.find(winPath) != std::string::npos);
    REQUIRE(rawFormatted.find(secretUrl) != std::string::npos);
}

TEST_CASE("redactSensitiveText handles home, forward-slash drive, and non-path tokens",
          "[domain][errors]") {
    REQUIRE(redactSensitiveText("").empty());
    REQUIRE(redactSensitiveText("open ~/Videos/clip.mp4 failed") == "open <redacted-path> failed");
    REQUIRE(redactSensitiveText("path=D:/Media/show.mkv") == "path=<redacted-path>");
    REQUIRE(redactSensitiveText("rtsp://user:pass@cam.local/live") == "<redacted-url>");
    REQUIRE(redactSensitiveText("ratio 1/2 and single /tmp ok") == "ratio 1/2 and single /tmp ok");
}
