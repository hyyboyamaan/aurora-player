#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/media/MediaItem.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace aurora::app {

struct RecentMediaEntry {
    domain::media::MediaItem item;
    std::int64_t lastPlayedEpochMs{0};
    std::chrono::milliseconds resumePosition{0};

    bool operator==(const RecentMediaEntry&) const = default;
};

class IRecentMediaStore {
public:
    virtual ~IRecentMediaStore() = default;

    virtual domain::errors::Result<void> recordPlayed(const RecentMediaEntry& entry) = 0;
    [[nodiscard]] virtual domain::errors::Result<std::vector<RecentMediaEntry>> listRecent(
        std::size_t limit
    ) const = 0;
    virtual domain::errors::Result<void> remove(const std::string& mediaId) = 0;
    virtual domain::errors::Result<void> clear() = 0;
};

} // namespace aurora::app
