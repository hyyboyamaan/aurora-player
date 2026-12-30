#include "aurora/app/playback/SubtitleProviderService.hpp"
#include "aurora/domain/errors/Error.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "aurora/platform/CredentialStore.hpp"

#include <catch2/catch_test_macros.hpp>
#include <vector>

using namespace aurora::app;
using namespace aurora::app::playback;
using namespace aurora::domain::errors;
using namespace aurora::domain::logging;
using namespace aurora::platform;

namespace {

class MockSubtitleProvider final : public ISubtitleProvider {
  public:
    std::string providerName() const override {
        return "OpenSubtitles-Mock";
    }
    std::string attributionNotice() const override {
        return "Subtitles via OpenSubtitles (CC/Attributed)";
    }
    SubtitleRateLimitHint rateLimitHint() const noexcept override {
        return {39, 0};
    }

    Result<std::vector<SubtitleSearchResult>> search(const SubtitleSearchQuery& query,
                                                     const SensitiveString&) override {
        ++searchCalls;
        return Result<std::vector<SubtitleSearchResult>>::ok({
            SubtitleSearchResult{"mock", "sub-1", query.title, query.languageIso639, "srt",
                                 attributionNotice(), 42},
        });
    }

    Result<SubtitleDownloadPayload> download(const SubtitleSearchResult& item,
                                             const SensitiveString&) override {
        if (oversizedDownload) {
            return Result<SubtitleDownloadPayload>::ok(SubtitleDownloadPayload{
                "huge.srt", "srt",
                std::string(SubtitleProviderService::kMaxSubtitlePayloadBytes + 10, 'A'),
                attributionNotice()});
        }
        return Result<SubtitleDownloadPayload>::ok(SubtitleDownloadPayload{
            "movie.srt", item.formatExtension, "1\n00:00:01,000 --> 00:00:02,000\nHello\x01\n",
            attributionNotice()});
    }

    int searchCalls{0};
    bool oversizedDownload{false};
};

class CapturingLogger final : public ILogger {
  public:
    LogLevel minLevel() const noexcept override {
        return LogLevel::Debug;
    }
    void log(LogLevel level, std::string_view category, std::string_view message,
             std::vector<LogField> fields) override {
        (void)level;
        (void)category;
        (void)message;
        recordedFields.insert(recordedFields.end(), fields.begin(), fields.end());
    }
    std::vector<LogField> recordedFields;
};

} // namespace

TEST_CASE("Slice 111: SubtitleProviderService consent, credential redaction, and trust caps",
          "[app][subtitle_provider]") {
    MockSubtitleProvider provider;
    SessionOnlyCredentialStore creds;
    CapturingLogger logger;
    REQUIRE(creds.put(SubtitleProviderService::kCredentialKey, SensitiveString("SECRET_API_KEY_99"))
                .isOk());

    SubtitleProviderService svc(provider, [&](std::string_view k) { return creds.get(k); }, logger);
    SubtitleSearchQuery q{"Example Movie", "en", "deadbeef", false};

    // Master switch off -> blocked.
    REQUIRE(svc.search(q).isErr());
    REQUIRE(provider.searchCalls == 0);

    // Master switch on, but no consent -> blocked.
    svc.setOnlineSubtitlesEnabled(true);
    REQUIRE(svc.search(q).isErr());
    REQUIRE(provider.searchCalls == 0);

    // Transmission preview has no API key or path.
    const auto preview = SubtitleProviderService::buildTransmissionPreview(q);
    REQUIRE(preview.find("Example Movie") != std::string::npos);
    REQUIRE(preview.find("SECRET_API_KEY_99") == std::string::npos);

    // Confirmed search succeeds & logs never contain API key.
    q.userConfirmedTransmission = true;
    auto results = svc.search(q);
    REQUIRE(results.isOk());
    REQUIRE(results.value().size() == 1);
    for (const auto& f : logger.recordedFields) {
        REQUIRE(f.value.find("SECRET_API_KEY_99") == std::string::npos);
    }

    // Valid download sanitizes control chars.
    auto dl = svc.downloadValidated(results.value()[0]);
    REQUIRE(dl.isOk());
    REQUIRE(dl.value().contentUtf8.find('\x01') == std::string::npos);

    // Disallowed extension & oversized payload rejected.
    SubtitleSearchResult badExt = results.value()[0];
    badExt.formatExtension = "exe";
    REQUIRE(svc.downloadValidated(badExt).isErr());

    provider.oversizedDownload = true;
    REQUIRE(svc.downloadValidated(results.value()[0]).isErr());
}
