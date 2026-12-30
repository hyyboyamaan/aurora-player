#pragma once

#include "aurora/domain/logging/ILogger.hpp"

#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace aurora::domain::playback {

struct ChapterInfo {
    std::size_t index{0};
    std::string title;
    std::chrono::milliseconds startTime{0};
    std::optional<std::chrono::milliseconds> endTime{};

    bool operator==(const ChapterInfo&) const = default;
};

[[nodiscard]] std::vector<ChapterInfo>
normalizeChapters(const std::vector<ChapterInfo>& raw,
                  std::optional<std::chrono::milliseconds> mediaDuration, logging::ILogger& logger);

[[nodiscard]] std::optional<std::size_t>
currentChapterIndex(const std::vector<ChapterInfo>& chapters,
                    std::chrono::milliseconds position) noexcept;

} // namespace aurora::domain::playback
