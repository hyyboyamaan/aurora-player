#include "aurora/playback/IPlaybackEngine.hpp"

#include <catch2/catch_test_macros.hpp>
#include <type_traits>

using namespace aurora::playback;
using namespace aurora::domain::errors;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;

namespace {

class StubMockEngine final : public IPlaybackEngine {
  public:
    PlaybackCapabilities capabilities() const noexcept override {
        return PlaybackCapabilities::none();
    }
    Result<void> load(const MediaLocator&, const LoadOptions&) override {
        return Result<void>::ok();
    }
    Result<void> play() override {
        return Result<void>::ok();
    }
    Result<void> pause() override {
        return Result<void>::ok();
    }
    Result<void> stop() override {
        return Result<void>::ok();
    }
    Result<void> seek(const SeekRequest&) override {
        return Result<void>::ok();
    }
    Result<void> setVolume(double) override {
        return Result<void>::ok();
    }
    Result<void> setMute(bool) override {
        return Result<void>::ok();
    }
    Result<void> setSpeed(double) override {
        return Result<void>::ok();
    }
    Result<void> selectTrack(TrackKind, std::optional<std::int64_t>) override {
        return Result<void>::ok();
    }
    Result<void> addExternalSubtitle(const MediaLocator&) override {
        return Result<void>::ok();
    }
    Result<void> setAudioDelay(std::chrono::milliseconds) override {
        return Result<void>::ok();
    }
    Result<void> setSubtitleDelay(std::chrono::milliseconds) override {
        return Result<void>::ok();
    }
    Result<PropertyValue> getProperty(std::string_view) const override {
        return Result<PropertyValue>::ok(false);
    }
    Result<void> setProperty(std::string_view, const PropertyValue&) override {
        return Result<void>::ok();
    }
    SubscriptionId subscribe(IEngineEventListener*) override {
        return 1;
    }
    void unsubscribe(SubscriptionId) override {}
    void shutdown() noexcept override {}
};

} // namespace

TEST_CASE("IPlaybackEngine is abstract, mockable, and exposes closed EngineEvent variant",
          "[playback][interface]") {
    static_assert(std::is_abstract_v<IPlaybackEngine>);
    static_assert(std::variant_size_v<EngineEvent> == 9);

    StubMockEngine engine;
    IPlaybackEngine& iface = engine;
    REQUIRE(iface.capabilities() == PlaybackCapabilities::none());
    REQUIRE(iface.play().isOk());
    iface.shutdown();
}
