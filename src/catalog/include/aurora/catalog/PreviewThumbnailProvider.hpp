#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/perf/MemoryBudgets.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace aurora::catalog {

struct PreviewThumbRequest final {
    std::string mediaId;
    std::string contentFingerprint;
    std::int64_t timestampMs{0};
    std::int64_t durationMs{0};
    int width{160};
    int height{90};
    bool isNetworkStream{false};
};

struct PreviewThumbPolicy final {
    bool enabled{true};
    bool allowNetworkStreams{false};
    bool diskCacheEnabled{true};
    std::uint64_t maxMemoryBytes{8ULL * 1024ULL * 1024ULL};
    std::uint64_t negativeCacheTtlMs{30'000ULL};
};

struct PreviewThumbFrame final {
    std::int64_t bucketMs{0};
    int width{0};
    int height{0};
    std::vector<std::uint8_t> rgbaBytes;
};

class IPreviewFrameDecoder {
  public:
    virtual ~IPreviewFrameDecoder() = default;
    [[nodiscard]] virtual domain::errors::Result<PreviewThumbFrame>
    decodeFrame(const PreviewThumbRequest& req, std::int64_t bucketMs) = 0;
};

class PreviewThumbnailProvider final {
  public:
    explicit PreviewThumbnailProvider(IPreviewFrameDecoder* decoder,
                                      PreviewThumbPolicy policy = {});

    [[nodiscard]] static std::int64_t computeBucketMs(std::int64_t timestampMs,
                                                      std::int64_t durationMs) noexcept;
    [[nodiscard]] static std::string cacheKey(const PreviewThumbRequest& req,
                                              std::int64_t bucketMs);

    void setPolicy(const PreviewThumbPolicy& policy);
    void setAppActive(bool active) noexcept {
        appActive_ = active;
    }

    std::uint64_t enqueueScrubRequest(const PreviewThumbRequest& req, std::uint64_t nowMs);
    [[nodiscard]] domain::errors::Result<PreviewThumbFrame>
    processLatestForMedia(std::string_view mediaId, std::uint64_t nowMs);

    [[nodiscard]] std::size_t pendingCount() const noexcept {
        return latestPending_.size();
    }
    [[nodiscard]] std::uint64_t memoryUsageBytes() const noexcept {
        return memoryCache_.currentBytes();
    }
    [[nodiscard]] std::size_t diskWritesCount() const noexcept {
        return diskWritesCount_;
    }

  private:
    IPreviewFrameDecoder* decoder_{nullptr};
    PreviewThumbPolicy policy_;
    bool appActive_{true};
    std::uint64_t nextRequestId_{1};
    std::size_t diskWritesCount_{0};
    domain::perf::BoundedLruByteCache<std::string, PreviewThumbFrame> memoryCache_;
    std::unordered_map<std::string, PreviewThumbRequest> latestPending_;
    std::unordered_map<std::string, std::uint64_t> negativeCacheUntilMs_;
};

} // namespace aurora::catalog
