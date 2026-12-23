#include "aurora/app/storage/RecentMediaStore.hpp"

#include "aurora/domain/errors/ErrorCode.hpp"
#include "aurora/domain/media/MediaLocator.hpp"

#include <algorithm>
#include <optional>
#include <sstream>
#include <utility>

namespace aurora::app::storage {

using namespace aurora::domain::errors;
using namespace aurora::domain::logging;
using namespace aurora::domain::media;

namespace {

std::string joinPath(std::string_view dir, std::string_view leaf) {
    if (dir.empty()) {
        return std::string(leaf);
    }
    if (dir.back() == '/' || dir.back() == '\\') {
        return std::string(dir) + std::string(leaf);
    }
    return std::string(dir) + "/" + std::string(leaf);
}

std::string escapeField(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (const char ch : s) {
        if (ch == '\\') {
            out += "\\\\";
        } else if (ch == '\t') {
            out += "\\t";
        } else if (ch == '\n') {
            out += "\\n";
        } else if (ch == '\r') {
            out += "\\r";
        } else {
            out.push_back(ch);
        }
    }
    return out;
}

std::string unescapeField(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            const char next = s[i + 1];
            if (next == '\\') {
                out.push_back('\\');
                ++i;
                continue;
            }
            if (next == 't') {
                out.push_back('\t');
                ++i;
                continue;
            }
            if (next == 'n') {
                out.push_back('\n');
                ++i;
                continue;
            }
            if (next == 'r') {
                out.push_back('\r');
                ++i;
                continue;
            }
        }
        out.push_back(s[i]);
    }
    return out;
}

std::vector<std::string> splitTabs(const std::string& line) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (true) {
        const std::size_t pos = line.find('\t', start);
        if (pos == std::string::npos) {
            parts.push_back(line.substr(start));
            break;
        }
        parts.push_back(line.substr(start, pos - start));
        start = pos + 1;
    }
    return parts;
}

std::string locatorKey(const MediaLocator& loc) {
    return std::to_string(static_cast<int>(loc.kind())) + ":" + std::string(loc.rawString());
}

Result<MediaLocator> locatorFromKindAndRaw(LocatorKind kind, std::string raw) {
    switch (kind) {
    case LocatorKind::LocalPath:
        return MediaLocator::fromLocalPath(std::move(raw));
    case LocatorKind::ContentUri:
        return MediaLocator::fromContentUri(std::move(raw));
    case LocatorKind::NetworkUrl:
        return MediaLocator::fromNetworkUrl(std::move(raw));
    }
    return MediaLocator::fromLocalPath(std::move(raw));
}

} // namespace

JsonRecentMediaStore::JsonRecentMediaStore(std::string storageDir, IFileSystem& fs, ILogger& logger,
                                           std::size_t maxEntries, bool historyEnabled)
    : storageDir_(std::move(storageDir)), fs_(fs), logger_(logger),
      maxEntries_(std::max<std::size_t>(1, maxEntries)), historyEnabled_(historyEnabled) {
    if (historyEnabled_) {
        loadFromDisk();
    }
}

std::string JsonRecentMediaStore::storePath() const {
    return joinPath(storageDir_, "recents.tsv");
}

std::string JsonRecentMediaStore::tempPath() const {
    return joinPath(storageDir_, "recents.tsv.tmp");
}

void JsonRecentMediaStore::setHistoryEnabled(bool enabled) {
    historyEnabled_ = enabled;
    if (!historyEnabled_) {
        (void)clear();
    }
}

void JsonRecentMediaStore::setMaxEntries(std::size_t maxEntries) {
    maxEntries_ = std::max<std::size_t>(1, maxEntries);
    if (entries_.size() > maxEntries_) {
        while (entries_.size() > maxEntries_) {
            entries_.pop_back();
        }
        if (historyEnabled_) {
            (void)flushToDisk();
        }
    }
}

Result<void> JsonRecentMediaStore::recordPlayed(const RecentMediaEntry& entry) {
    if (!historyEnabled_) {
        return Result<void>::ok();
    }
    const std::string key = locatorKey(entry.item.locator());
    entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
                                  [&](const RecentMediaEntry& existing) {
                                      return existing.item.id() == entry.item.id() ||
                                             locatorKey(existing.item.locator()) == key;
                                  }),
                   entries_.end());

    entries_.insert(entries_.begin(), entry);
    while (entries_.size() > maxEntries_) {
        entries_.pop_back();
    }
    return flushToDisk();
}

Result<std::vector<RecentMediaEntry>> JsonRecentMediaStore::listRecent(std::size_t limit) const {
    if (!historyEnabled_ || limit == 0) {
        return Result<std::vector<RecentMediaEntry>>::ok({});
    }
    const std::size_t count = std::min(limit, entries_.size());
    return Result<std::vector<RecentMediaEntry>>::ok(std::vector<RecentMediaEntry>(
        entries_.begin(), entries_.begin() + static_cast<std::ptrdiff_t>(count)));
}

Result<void> JsonRecentMediaStore::remove(const std::string& mediaId) {
    const auto oldSize = entries_.size();
    entries_.erase(
        std::remove_if(entries_.begin(), entries_.end(),
                       [&](const RecentMediaEntry& e) { return e.item.id() == mediaId; }),
        entries_.end());
    if (entries_.size() == oldSize) {
        return Result<void>::ok();
    }
    return flushToDisk();
}

Result<void> JsonRecentMediaStore::clear() {
    entries_.clear();
    if (fs_.exists(storePath())) {
        (void)fs_.removeFile(storePath());
    }
    if (fs_.exists(tempPath())) {
        (void)fs_.removeFile(tempPath());
    }
    return Result<void>::ok();
}

bool JsonRecentMediaStore::isEntryAvailable(const RecentMediaEntry& entry) const {
    if (!entry.item.locator().isLocalPath()) {
        return true;
    }
    return fs_.exists(entry.item.locator().rawString());
}

std::string JsonRecentMediaStore::safeDisplayLabel(const RecentMediaEntry& entry) {
    if (!entry.item.displayTitle().empty()) {
        return entry.item.displayTitle();
    }
    const std::string_view v = entry.item.locator().rawString();
    if (entry.item.locator().isLocalPath()) {
        const std::size_t pos = v.find_last_of("/\\");
        return std::string((pos != std::string_view::npos && pos + 1 < v.size()) ? v.substr(pos + 1)
                                                                                 : v);
    }
    return std::string("<") + std::to_string(static_cast<int>(entry.item.locator().kind())) + ">";
}

void JsonRecentMediaStore::loadFromDisk() {
    entries_.clear();
    if (!fs_.exists(storePath())) {
        return;
    }
    auto readRes = fs_.readFile(storePath());
    if (readRes.isErr()) {
        logger_.log(LogLevel::Warn, "recents", "failed to load recent media store");
        return;
    }

    std::istringstream iss(readRes.value());
    std::string line;
    while (std::getline(iss, line)) {
        if (line.empty()) {
            continue;
        }
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const auto parts = splitTabs(line);
        if (parts.size() < 7) {
            continue;
        }
        try {
            const auto kind = static_cast<LocatorKind>(std::stoi(parts[1]));
            const std::int64_t durationMs = std::stoll(parts[4]);
            const std::int64_t lastPlayedMs = std::stoll(parts[5]);
            const std::int64_t resumeMs = std::stoll(parts[6]);

            auto locRes = locatorFromKindAndRaw(kind, unescapeField(parts[2]));
            if (locRes.isErr()) {
                continue;
            }
            const std::optional<std::chrono::milliseconds> dur =
                durationMs > 0 ? std::optional<std::chrono::milliseconds>(
                                     std::chrono::milliseconds{durationMs})
                               : std::nullopt;
            auto itemRes = MediaItem::create(unescapeField(parts[0]), std::move(locRes.value()),
                                             unescapeField(parts[3]), dur);
            if (itemRes.isErr()) {
                continue;
            }
            entries_.push_back(RecentMediaEntry{
                .item = std::move(itemRes.value()),
                .lastPlayedEpochMs = lastPlayedMs,
                .resumePosition = std::chrono::milliseconds{std::max<std::int64_t>(0, resumeMs)},
            });
        } catch (...) {
            continue;
        }
        if (entries_.size() >= maxEntries_) {
            break;
        }
    }
}

Result<void> JsonRecentMediaStore::flushToDisk() const {
    if (auto dirRes = fs_.ensureDirectory(storageDir_); dirRes.isErr()) {
        return dirRes;
    }
    std::ostringstream oss;
    for (const auto& e : entries_) {
        const std::int64_t durMs = e.item.duration().has_value() ? e.item.duration()->count() : 0;
        oss << escapeField(e.item.id()) << '\t' << static_cast<int>(e.item.locator().kind()) << '\t'
            << escapeField(e.item.locator().rawString()) << '\t'
            << escapeField(e.item.displayTitle()) << '\t' << durMs << '\t' << e.lastPlayedEpochMs
            << '\t' << e.resumePosition.count() << '\n';
    }
    if (auto wRes = fs_.writeTempAndSync(tempPath(), oss.str()); wRes.isErr()) {
        return wRes;
    }
    return fs_.renameFile(tempPath(), storePath());
}

} // namespace aurora::app::storage
