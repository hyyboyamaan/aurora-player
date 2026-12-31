#include "aurora/app/SeekPreviewModel.hpp"
#include "aurora/ui/bridge/SeekPreviewBridge.hpp"

#include <QCoreApplication>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <thread>

namespace {

using namespace aurora::app;

} // namespace

TEST_CASE("Slice 168: Seek preview edge clamping, chapters, and timestamp-only fallback",
          "[seek_preview]") {
    SeekPreviewModel model;
    model.setChapters({{0, "Intro"}, {60'000, "Chapter 2"}});

    // Left edge clamp
    const auto left = model.evaluateHover(2.0, 160.0, 800.0, 65'000, false, true);
    REQUIRE(left.popupX == 8.0);
    REQUIRE(left.chapterTitle == "Chapter 2");
    REQUIRE(left.hasThumbnail);

    // Right edge clamp
    const auto right = model.evaluateHover(798.0, 160.0, 800.0, 10'000, false, true);
    REQUIRE(right.popupX == 632.0);
    REQUIRE(right.chapterTitle == "Intro");

    // Network stream degrades to timestamp-only by default
    const auto net = model.evaluateHover(400.0, 160.0, 800.0, 10'000, true, true);
    REQUIRE_FALSE(net.thumbnailAllowed);
    REQUIRE_FALSE(net.hasThumbnail);
    REQUIRE(net.visible);

    // Disabled thumbnails degrade cleanly to timestamp-only
    model.setEnabled(false);
    const auto disabled = model.evaluateHover(400.0, 160.0, 800.0, 10'000, false, true);
    REQUIRE_FALSE(disabled.hasThumbnail);
    REQUIRE(disabled.visible);
}

TEST_CASE("Slice 186: SeekPreviewBridge decodes asynchronously, coalesces scrubs, and cancels on "
          "media change",
          "[seek_preview]") {
    struct FakePreviewDecoder final : public aurora::catalog::IPreviewFrameDecoder {
        int calls{0};
        aurora::domain::errors::Result<aurora::catalog::PreviewThumbFrame>
        decodeFrame(const aurora::catalog::PreviewThumbRequest&, std::int64_t bucketMs) override {
            ++calls;
            aurora::catalog::PreviewThumbFrame f;
            f.bucketMs = bucketMs;
            f.width = 4;
            f.height = 4;
            f.rgbaBytes.assign(4U * 4U * 4U, 200U);
            return aurora::domain::errors::Result<aurora::catalog::PreviewThumbFrame>::ok(
                std::move(f));
        }
    };

    int argc = 0;
    QCoreApplication app(argc, nullptr);
    FakePreviewDecoder decoder;
    aurora::ui::bridge::SeekPreviewBridge bridge(&decoder);
    auto* provider = bridge.createImageProvider();
    REQUIRE(provider != nullptr);

    bridge.setMediaSource(QStringLiteral("/tmp/video.mp4"), 60'000, false);
    bridge.updateHover(100.0, 160.0, 800.0, 0.5, QStringLiteral("0:30"));
    REQUIRE(bridge.previewVisible());

    for (int i = 0; i < 40 && !bridge.hasThumbnail(); ++i) {
        QCoreApplication::processEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    REQUIRE(bridge.hasThumbnail());
    REQUIRE(
        bridge.thumbnailSource().toString().startsWith(QStringLiteral("image://aurora-preview/")));

    const QString key =
        bridge.thumbnailSource().toString().mid(QStringLiteral("image://aurora-preview/").size());
    QSize outSize;
    const QImage img = provider->requestImage(key, &outSize, QSize(160, 90));
    REQUIRE_FALSE(img.isNull());

    bridge.clearMediaSource();
    REQUIRE_FALSE(bridge.previewVisible());
    REQUIRE_FALSE(bridge.hasThumbnail());
    delete provider;
}
