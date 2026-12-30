#pragma once

#include "aurora/catalog/CatalogRepositories.hpp"
#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/media/MediaLocator.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace aurora::catalog {

struct MetadataExtractLimits {
    std::chrono::milliseconds timeout{3000};
    std::size_t maxStringBytes{512};
    std::size_t maxTagCount{64};
    std::size_t maxTagKeyBytes{128};
    std::size_t maxTagValueBytes{512};
    std::size_t maxChapters{256};
    std::size_t maxCoverArtBytes{4U * 1024U * 1024U};
};

struct RawChapterProbe {
    std::string title;
    std::int64_t startMs{0};
};

struct RawProbeOutput {
    std::string title;
    std::string artist;
    std::string album;
    std::int64_t durationMs{0};
    std::string videoCodec;
    std::string audioCodec;
    std::int32_t width{0};
    std::int32_t height{0};
    std::int32_t channels{0};
    std::vector<RawChapterProbe> chapters;
    std::vector<std::pair<std::string, std::string>> tags;
    std::vector<std::uint8_t> coverArtBytes;
    bool coverArtOversized{false};
};

struct NormalizedMetadata {
    std::string title;
    std::string artist;
    std::string album;
    std::int64_t durationMs{0};
    std::string videoCodec;
    std::string audioCodec;
    std::int32_t width{0};
    std::int32_t height{0};
    std::int32_t channels{0};
    std::vector<RawChapterProbe> chapters;
    std::map<std::string, std::string> tags;
    std::vector<std::uint8_t> coverArtBytes;
    bool coverArtTruncated{false};
};

class IMetadataProbeBackend {
  public:
    virtual ~IMetadataProbeBackend() = default;
    [[nodiscard]] virtual domain::errors::Result<RawProbeOutput>
    probe(const domain::media::MediaLocator& locator, std::size_t maxCoverArtBytes) = 0;
};

class IMetadataExtractor {
  public:
    virtual ~IMetadataExtractor() = default;
    [[nodiscard]] virtual domain::errors::Result<NormalizedMetadata>
    extract(const domain::media::MediaLocator& locator,
            const MetadataExtractLimits& limits = {}) = 0;
};

class SafeMetadataExtractor final : public IMetadataExtractor {
  public:
    explicit SafeMetadataExtractor(IMetadataProbeBackend& backend) : backend_(backend) {}

    [[nodiscard]] domain::errors::Result<NormalizedMetadata>
    extract(const domain::media::MediaLocator& locator,
            const MetadataExtractLimits& limits = {}) override;

    [[nodiscard]] static std::string sanitizeUtf8AndControl(std::string_view input,
                                                            std::size_t maxBytes);

    [[nodiscard]] static MediaMetadataRecord toCatalogRecord(std::int64_t mediaId,
                                                             const NormalizedMetadata& meta,
                                                             std::int64_t extractedAtMs);

  private:
    IMetadataProbeBackend& backend_;
};

/// Coordinates safe extraction with the catalog repository, recording typed errors
/// so failing files are not re-probed endlessly.
class CatalogMetadataSync {
  public:
    CatalogMetadataSync(IMetadataExtractor& extractor, IMediaRepository& repo)
        : extractor_(extractor), repo_(repo) {}

    domain::errors::Result<void> extractAndStore(std::int64_t mediaId,
                                                 const domain::media::MediaLocator& locator,
                                                 std::int64_t nowMs,
                                                 const MetadataExtractLimits& limits = {});

  private:
    IMetadataExtractor& extractor_;
    IMediaRepository& repo_;
};

} // namespace aurora::catalog
