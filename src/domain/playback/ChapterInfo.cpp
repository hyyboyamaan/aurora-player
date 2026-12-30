#include "aurora/domain/playback/ChapterInfo.hpp"

#include <algorithm>
#include <cctype>

namespace aurora::domain::playback {

namespace {

std::string sanitizeChapterTitle(std::string_view raw, std::size_t oneBasedIndex) {
    std::string clean;
    clean.reserve(raw.size());
    for (char ch : raw) {
        const auto uch = static_cast<unsigned char>(ch);
        if (uch < 0x20 || uch == 0x7F) {
            continue;
        }
        clean.push_back(ch);
    }
    if (clean.empty()) {
        return "Chapter " + std::to_string(oneBasedIndex);
    }
    if (clean.size() > 256) {
        clean.resize(256);
    }
    return clean;
}

} // namespace

std::vector<ChapterInfo> normalizeChapters(const std::vector<ChapterInfo>& raw,
                                           std::optional<std::chrono::milliseconds> mediaDuration,
                                           logging::ILogger& logger) {
    std::vector<ChapterInfo> valid;
    valid.reserve(raw.size());
    bool hadMalformed = false;

    for (const auto& ch : raw) {
        auto start = ch.startTime;
        if (start < std::chrono::milliseconds{0}) {
            start = std::chrono::milliseconds{0};
            hadMalformed = true;
        }
        if (mediaDuration.has_value() && *mediaDuration > std::chrono::milliseconds{0} &&
            start >= *mediaDuration) {
            hadMalformed = true;
            continue;
        }
        auto end = ch.endTime;
        if (end.has_value()) {
            if (*end <= start) {
                hadMalformed = true;
                end.reset();
            } else if (mediaDuration.has_value() && *mediaDuration > std::chrono::milliseconds{0} &&
                       *end > *mediaDuration) {
                *end = *mediaDuration;
                hadMalformed = true;
            }
        }
        ChapterInfo item;
        item.title = ch.title;
        item.startTime = start;
        item.endTime = end;
        valid.push_back(std::move(item));
    }

    if (!std::is_sorted(valid.begin(), valid.end(), [](const ChapterInfo& a, const ChapterInfo& b) {
            return a.startTime < b.startTime;
        })) {
        hadMalformed = true;
        std::stable_sort(
            valid.begin(), valid.end(),
            [](const ChapterInfo& a, const ChapterInfo& b) { return a.startTime < b.startTime; });
    }

    std::vector<ChapterInfo> deduped;
    deduped.reserve(valid.size());
    for (auto& cur : valid) {
        if (!deduped.empty() && cur.startTime == deduped.back().startTime) {
            hadMalformed = true;
            continue;
        }
        deduped.push_back(std::move(cur));
    }

    std::vector<ChapterInfo> normalized;
    normalized.reserve(deduped.size());
    for (std::size_t i = 0; i < deduped.size(); ++i) {
        auto& cur = deduped[i];
        if (i + 1 < deduped.size()) {
            const auto nextStart = deduped[i + 1].startTime;
            if (!cur.endTime.has_value() || *cur.endTime > nextStart) {
                if (cur.endTime.has_value() && *cur.endTime > nextStart) {
                    hadMalformed = true;
                }
                cur.endTime = nextStart;
            }
        } else if (!cur.endTime.has_value() && mediaDuration.has_value() &&
                   *mediaDuration > cur.startTime) {
            cur.endTime = *mediaDuration;
        }

        if (cur.endTime.has_value() && *cur.endTime <= cur.startTime) {
            hadMalformed = true;
            continue;
        }

        cur.index = normalized.size();
        cur.title = sanitizeChapterTitle(cur.title, cur.index + 1);
        normalized.push_back(std::move(cur));
    }

    if (hadMalformed) {
        AURORA_LOG_DEBUG(logger, "playback.chapters", "normalized malformed chapter entries",
                         logging::makeField("raw_count", raw.size()),
                         logging::makeField("normalized_count", normalized.size()));
    }
    return normalized;
}

std::optional<std::size_t> currentChapterIndex(const std::vector<ChapterInfo>& chapters,
                                               std::chrono::milliseconds position) noexcept {
    if (chapters.empty()) {
        return std::nullopt;
    }
    const auto clampedPos = std::max(std::chrono::milliseconds{0}, position);
    std::optional<std::size_t> result;
    for (std::size_t i = 0; i < chapters.size(); ++i) {
        if (chapters[i].startTime <= clampedPos) {
            result = i;
        } else {
            break;
        }
    }
    return result;
}

} // namespace aurora::domain::playback
