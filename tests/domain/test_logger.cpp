#include "aurora/domain/logging/ILogger.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "aurora/domain/logging/Sensitive.hpp"

#include <catch2/catch_test_macros.hpp>
#include <sstream>
#include <string>

using namespace aurora::domain::logging;

TEST_CASE("NullLogger drops all messages and reports Off", "[domain][logger]") {
    NullLogger logger;
    REQUIRE(logger.minLevel() == LogLevel::Off);
    REQUIRE_FALSE(logger.isEnabled(LogLevel::Error));

    int evalCount = 0;
    AURORA_LOG_ERROR(logger, "domain.test", "should not evaluate", makeField("n", ++evalCount));
    REQUIRE(evalCount == 0);
}

TEST_CASE("InMemoryLogger filters by level and avoids disabled argument evaluation",
          "[domain][logger]") {
    InMemoryLogger logger(LogLevel::Warn);
    REQUIRE_FALSE(logger.isEnabled(LogLevel::Info));
    REQUIRE(logger.isEnabled(LogLevel::Warn));
    REQUIRE(logger.isEnabled(LogLevel::Error));

    int debugEvalCount = 0;
    AURORA_LOG_DEBUG(logger, "domain.test", "ignored", makeField("n", ++debugEvalCount));
    REQUIRE(debugEvalCount == 0);
    REQUIRE(logger.records().empty());

    AURORA_LOG_WARN(logger, "domain.test", "seek clamped", makeField("pos_ms", 1200),
                    makeField("clamped", true));
    REQUIRE(logger.records().size() == 1);
    REQUIRE(logger.records()[0].level == LogLevel::Warn);
    REQUIRE(logger.records()[0].category == "domain.test");
    REQUIRE(logger.records()[0].fields.size() == 2);
    REQUIRE(logger.records()[0].fields[0].key == "pos_ms");
    REQUIRE(logger.records()[0].fields[0].value == "1200");
    REQUIRE(logger.records()[0].fields[1].value == "true");
}

TEST_CASE("Sensitive<T> never leaks via operator<<, makeField, or ConsoleLogger",
          "[domain][logger]") {
    const std::string secretPath = R"(C:\Users\alice\Private\secret_video.mkv)";
    const std::string secretUrl = "https://alice:hunter2@stream.example.com/live?token=topsecret";

    const Sensitive<std::string> wrappedPath(secretPath);
    const Sensitive<std::string> wrappedUrl(secretUrl);

    std::ostringstream directOss;
    directOss << wrappedPath << " " << wrappedUrl;
    REQUIRE(directOss.str() == "<redacted> <redacted>");
    REQUIRE(directOss.str().find("alice") == std::string::npos);
    REQUIRE(directOss.str().find("hunter2") == std::string::npos);

    std::ostringstream consoleStream;
    ConsoleLogger console(LogLevel::Info, consoleStream);
    AURORA_LOG_INFO(console, "playback.open", "opening media", makeField("path", wrappedPath),
                    makeField("url", wrappedUrl), makeField("attempt", 1));

    const std::string out = consoleStream.str();
    REQUIRE(out.find("secret_video.mkv") == std::string::npos);
    REQUIRE(out.find("topsecret") == std::string::npos);
    REQUIRE(out.find("path=<redacted>") != std::string::npos);
    REQUIRE(out.find("url=<redacted>") != std::string::npos);
    REQUIRE(out.find("attempt=1") != std::string::npos);

    // Explicit unwrap returns raw value only when requested
    REQUIRE(wrappedPath.unsafeUnwrap() == secretPath);
}
