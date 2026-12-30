#include "aurora/catalog/PreviewThumbnailProvider.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <algorithm>
#include <utility>

namespace aurora::catalog {

namespace {

using domain::errors::ErrorCode;
using domain::errors::makeError;
using domain::errors::Result;

} // namespace

PreviewThumbnailProvider::PreviewThumbnailProvider(IPreviewFrameDecoder* decoder,
                                                   PreviewThumbPolicy policy)
    : decoder_(decoder), policy_(policy), memoryCache_(policy.maxMemoryBytes) {}

std::int64_t PreviewThumbnailProvider::computeBucketMs(std::int64_t timestampMs,
                                                       std::int64_t durationMs) noexcept {
    const std::int64_t clampedTs = std::max<std::int64_t>(0, timestampMs);
    const std::int64_t stepMs = (durationMs >= 3'600'000) ? 10'000 : 2'000;
    return (clampedTs / stepMs) * stepMs;
}

std::string PreviewThumbnailProvider::cacheKey(const PreviewThumbRequest& req,
                                               std::int64_t bucketMs) {
    return req.contentFingerprint + "@" + std::to_string(bucketMs) + "_" +
           std::to_string(req.width) + "x" + std::to_string(req.height);
}

void PreviewThumbnailProvider::setPolicy(const PreviewThumbPolicy& policy) {
    policy_ = policy;
    memoryCache_.setMaxBytes(policy_.maxMemoryBytes);
}

std::uint64_t PreviewThumbnailProvider::enqueueScrubRequest(const PreviewThumbRequest& req,
                                                            std::uint64_t) {
    if (!policy_.enabled || !appActive_) {
        return 0;
    }
    if (req.isNetworkStream && !policy_.allowNetworkStreams) {
        return 0;
    }
    // Coalesce: overwrite any prior un-processed scrub request for the same mediaId.
    latestPending_.insert_or_assign(req.mediaId, req);
    return nextRequestId_++;
}

Result<PreviewThumbFrame> PreviewThumbnailProvider::processLatestForMedia(std::string_view mediaId,
                                                                          std::uint64_t nowMs) {
    if (!policy_.enabled || !appActive_) {
        return Result<PreviewThumbFrame>::err(
            makeError(ErrorCode::PlatformPermissionDenied, "error.thumbs.disabled_or_inactive",
                      "Preview thumbnails disabled or app inactive", false));
    }
    const auto it = latestPending_.find(std::string(mediaId));
    if (it == latestPending_.end()) {
        return Result<PreviewThumbFrame>::err(
            makeError(ErrorCode::InternalInvalidState, "error.thumbs.no_pending_request",
                      "No pending scrub request for mediaId", false));
    }
    const PreviewThumbRequest req = std::move(it->second);
    latestPending_.erase(it);

    const std::int64_t bucket = computeBucketMs(req.timestampMs, req.durationMs);
    const std::string key = cacheKey(req, bucket);

    if (const auto cached = memoryCache_.get(key); cached.has_value()) {
        return Result<PreviewThumbFrame>::ok(*cached);
    }

    if (const auto negIt = negativeCacheUntilMs_.find(key); negIt != negativeCacheUntilMs_.end()) {
        if (nowMs < negIt->second) {
            return Result<PreviewThumbFrame>::err(
                makeError(ErrorCode::FileUnsupportedFormat, "error.thumbs.negative_cached",
                          "Recent thumbnail decode failed", false));
        }
        negativeCacheUntilMs_.erase(negIt);
    }

    if (decoder_ == nullptr) {
        return Result<PreviewThumbFrame>::err(makeError(ErrorCode::InternalInvalidState,
                                                        "error.thumbs.no_decoder",
                                                        "No preview decoder configured", false));
    }

    auto decoded = decoder_->decodeFrame(req, bucket);
    if (decoded.isErr()) {
        negativeCacheUntilMs_.insert_or_assign(key, nowMs + policy_.negativeCacheTtlMs);
        return decoded;
    }

    const std::uint64_t weight = std::max<std::uint64_t>(
        64ULL, static_cast<std::uint64_t>(decoded.value().rgbaBytes.size()));
    memoryCache_.put(key, decoded.value(), weight);
    if (policy_.diskCacheEnabled) {
        ++diskWritesCount_;
    }
    return decoded;
}

} // namespace aurora::catalog
