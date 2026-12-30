#include "aurora/catalog/PreviewThumbnailProvider.hpp"
#include "aurora/domain/errors/Error.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

using namespace aurora::catalog;
using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::makeError;
using aurora::domain::errors::Result;

class FakePreviewDecoder final : public IPreviewFrameDecoder {
  public:
    Result<PreviewThumbFrame> decodeFrame(const PreviewThumbRequest& req,
                                          std::int64_t bucketMs) override {
        ++decodeCalls;
        if (failDecode) {
            return Result<PreviewThumbFrame>::err(
                makeError(ErrorCode::FileUnsupportedFormat, "error.decode", "bad frame", false));
        }
        PreviewThumbFrame frame;
        frame.bucketMs = bucketMs;
        frame.width = req.width;
        frame.height = req.height;
        frame.rgbaBytes.assign(static_cast<std::size_t>(req.width * req.height), 0x7fU);
        return Result<PreviewThumbFrame>::ok(std::move(frame));
    }

    int decodeCalls{0};
    bool failDecode{false};
};

} // namespace

TEST_CASE("Slice 167: Preview thumbnail coalescing, bounded LRU, and privacy controls",
          "[preview_thumbs]") {
    FakePreviewDecoder decoder;
    PreviewThumbPolicy policy;
    policy.maxMemoryBytes = 20'000;
    policy.diskCacheEnabled = false;
    PreviewThumbnailProvider provider(&decoder, policy);

    PreviewThumbRequest req;
    req.mediaId = "vid-1";
    req.contentFingerprint = "sha256:abc";
    req.durationMs = 120'000;

    // Rapid scrub: 10 requests coalesce to only 1 decode for latest timestamp
    for (int i = 0; i < 10; ++i) {
        req.timestampMs = i * 5'000;
        REQUIRE(provider.enqueueScrubRequest(req, 1000) > 0);
    }
    REQUIRE(provider.pendingCount() == 1);

    auto res = provider.processLatestForMedia("vid-1", 1000);
    REQUIRE(res.isOk());
    REQUIRE(res.value().bucketMs == 44'000);
    REQUIRE(decoder.decodeCalls == 1);
    REQUIRE(provider.diskWritesCount() == 0);
    REQUIRE(provider.memoryUsageBytes() <= policy.maxMemoryBytes);

    // Network streams excluded by default
    PreviewThumbRequest netReq = req;
    netReq.isNetworkStream = true;
    REQUIRE(provider.enqueueScrubRequest(netReq, 2000) == 0);

    // Negative caching prevents decode storms on broken frames
    decoder.failDecode = true;
    req.timestampMs = 60'000;
    REQUIRE(provider.enqueueScrubRequest(req, 3000) > 0);
    REQUIRE(provider.processLatestForMedia("vid-1", 3000).isErr());
    REQUIRE(decoder.decodeCalls == 2);

    REQUIRE(provider.enqueueScrubRequest(req, 4000) > 0);
    REQUIRE(provider.processLatestForMedia("vid-1", 4000).isErr());
    REQUIRE(decoder.decodeCalls == 2); // served from negative cache
}
