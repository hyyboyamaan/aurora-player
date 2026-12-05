#pragma once

// Domain media models must remain pure C++20 (no Qt, libmpv, or OS platform headers)
// so domain invariants are engine-agnostic and headlessly testable across all targets.

#include "aurora/domain/errors/Result.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace aurora::domain::media {

struct StreamSummary {
    std::uint32_t videoStreams{0};
    std::uint32_t audioStreams{0};
    std::uint32_t subtitleStreams{0};

    bool operator==(const StreamSummary&) const = default;
};

struct ChapterPlaceholder {
    std::string title;
    std::chrono::milliseconds startTime{0};

    bool operator==(const ChapterPlaceholder&) const = default;
};

struct MediaMetadata {
    std::optional<std::string> title{};
    std::optional<std::string> artist{};
    std::optional<std::string> album{};
    std::optional<std::int32_t> year{};
    std::optional<std::string> container{};
    std::optional<std::chrono::milliseconds> duration{};
    std::optional<StreamSummary> streams{};
    std::vector<ChapterPlaceholder> chapters{};

    [[nodiscard]] static errors::Result<MediaMetadata> create(MediaMetadata candidate);

    bool operator==(const MediaMetadata&) const = default;
};

} // namespace aurora::domain::media
