#include "aurora/catalog/CatalogScanner.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <functional>
#include <system_error>

namespace aurora::catalog {
namespace {

std::string toLowerAscii(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

std::string computeLocatorHash(std::int64_t rootId, std::string_view relPath) {
    std::uint64_t h = 14695981039346656037ULL;
    const std::string key = std::to_string(rootId) + ":" + std::string(relPath);
    for (const char c : key) {
        h ^= static_cast<unsigned char>(c);
        h *= 1099511628211ULL;
    }
    return std::to_string(h);
}

CatalogMediaKind classifyMediaKind(std::string_view path) noexcept {
    const std::size_t dot = path.rfind('.');
    if (dot == std::string_view::npos) {
        return CatalogMediaKind::Unknown;
    }
    const std::string ext = toLowerAscii(path.substr(dot));
    if (ext == ".mp3" || ext == ".flac" || ext == ".aac" || ext == ".ogg" || ext == ".opus" ||
        ext == ".wav" || ext == ".m4a" || ext == ".alac" || ext == ".wma") {
        return CatalogMediaKind::Audio;
    }
    return CatalogMediaKind::Video;
}

} // namespace

bool CatalogScanner::isSupportedMediaExtension(std::string_view path) noexcept {
    const std::size_t dot = path.rfind('.');
    if (dot == std::string_view::npos) {
        return false;
    }
    const std::string ext = toLowerAscii(path.substr(dot));
    static constexpr std::string_view kExts[] = {
        ".mp4", ".mkv",  ".webm", ".avi", ".mov",  ".m4v", ".ts",  ".m2ts",
        ".mp3", ".flac", ".aac",  ".ogg", ".opus", ".wav", ".m4a", ".alac",
    };
    for (const auto& candidate : kExts) {
        if (ext == candidate) {
            return true;
        }
    }
    return false;
}

bool CatalogScanner::isOsJunkOrHidden(std::string_view relPath, bool skipHidden) noexcept {
    if (relPath.empty()) {
        return true;
    }
    std::size_t start = 0;
    while (start < relPath.size()) {
        const std::size_t slash = relPath.find('/', start);
        const std::size_t end = (slash == std::string_view::npos) ? relPath.size() : slash;
        const std::string_view seg = relPath.substr(start, end - start);
        if (!seg.empty()) {
            if (skipHidden && seg.front() == '.') {
                return true;
            }
            const std::string low = toLowerAscii(seg);
            if (low == "thumbs.db" || low == "desktop.ini" || low == ".ds_store" ||
                low == "$recycle.bin" || low == "system volume information") {
                return true;
            }
        }
        start = (slash == std::string_view::npos) ? relPath.size() : slash + 1;
    }
    return false;
}

void StdDirectoryWalker::walk(std::string_view rootUri, const ScannerConfig& config,
                              const std::function<bool(const ScannedFileEntry&)>& visitor) const {
    const std::filesystem::path rootPath(rootUri);
    std::error_code ec;
    if (!std::filesystem::exists(rootPath, ec) || !std::filesystem::is_directory(rootPath, ec)) {
        return;
    }

    std::function<bool(const std::filesystem::path&, std::size_t)> walkDir =
        [&](const std::filesystem::path& dir, std::size_t depth) -> bool {
        if (depth > config.maxDepth) {
            return true;
        }
        if (std::filesystem::exists(dir / ".nomedia", ec)) {
            return true;
        }
        std::filesystem::directory_iterator it(
            dir, std::filesystem::directory_options::skip_permission_denied, ec);
        if (ec) {
            return true;
        }
        for (const auto& entry : it) {
            const std::filesystem::path& p = entry.path();
            const bool isSymlink = entry.is_symlink(ec);
            if (isSymlink && !config.followSymlinks) {
                continue;
            }
            std::filesystem::path rel = std::filesystem::relative(p, rootPath, ec);
            if (ec) {
                continue;
            }
            std::string relStr = rel.generic_string();
            if (CatalogScanner::isOsJunkOrHidden(relStr, config.skipHidden)) {
                continue;
            }
            if (entry.is_directory(ec)) {
                if (!walkDir(p, depth + 1)) {
                    return false;
                }
            } else if (entry.is_regular_file(ec)) {
                const auto fSize = static_cast<std::int64_t>(entry.file_size(ec));
                const auto fTime = entry.last_write_time(ec);
                const auto mtimeMs =
                    std::chrono::duration_cast<std::chrono::milliseconds>(fTime.time_since_epoch())
                        .count();
                if (!visitor(ScannedFileEntry{relStr, p.generic_string(), fSize, mtimeMs, false,
                                              isSymlink, depth})) {
                    return false;
                }
            }
        }
        return true;
    };

    (void)walkDir(rootPath, 0);
}

CatalogScanner::CatalogScanner(aurora::persistence::SqliteDatabase& db, IDirectoryWalker& walker,
                               IMetadataExtractor* extractor)
    : db_(db), walker_(walker), extractor_(extractor) {}

ScanProgress CatalogScanner::scanRoot(std::int64_t rootId, std::string_view rootUri,
                                      const ScannerConfig& config,
                                      const std::atomic<bool>& cancelFlag,
                                      ProgressCallback onProgress) {
    ScanProgress progress;
    progress.stage = ScanStage::Walking;

    std::vector<ScannedFileEntry> batch;
    batch.reserve((std::min)(config.batchWriteSize, config.maxQueueSize));

    SqliteMediaRepository mediaRepo(db_);
    auto lastEmit = std::chrono::steady_clock::now();

    auto emitProgress = [&](bool force) {
        if (!onProgress) {
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        if (force || now - lastEmit >= config.progressThrottle) {
            lastEmit = now;
            onProgress(progress);
        }
    };

    auto flushBatch = [&]() {
        if (batch.empty()) {
            return;
        }
        progress.stage = ScanStage::Writing;
        aurora::persistence::SqliteTransaction txn(db_);
        if (txn.begin().isErr()) {
            return;
        }
        const auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                               std::chrono::system_clock::now().time_since_epoch())
                               .count();
        for (const auto& f : batch) {
            if (cancelFlag.load(std::memory_order_relaxed)) {
                break;
            }
            const std::string hash = computeLocatorHash(rootId, f.relativePath);
            auto idRes = mediaRepo.upsert(MediaItemRecord{
                0,
                rootId,
                0,
                "",
                hash,
                f.relativePath,
                f.sizeBytes,
                f.mtimeMs,
                classifyMediaKind(f.relativePath),
                std::nullopt,
                nowMs,
                nowMs,
            });
            if (idRes.isOk()) {
                ++progress.writtenCount;
                if (extractor_ != nullptr) {
                    if (auto loc = domain::media::MediaLocator::fromLocalPath(f.absoluteOrUri);
                        loc.isOk()) {
                        CatalogMetadataSync sync(*extractor_, mediaRepo);
                        (void)sync.extractAndStore(idRes.value(), loc.value(), nowMs);
                        ++progress.probedCount;
                    }
                }
            }
        }
        (void)txn.commit();
        batch.clear();
        emitProgress(false);
    };

    walker_.walk(rootUri, config, [&](const ScannedFileEntry& entry) -> bool {
        if (cancelFlag.load(std::memory_order_relaxed)) {
            progress.cancelled = true;
            return false;
        }
        if (entry.depth > config.maxDepth ||
            isOsJunkOrHidden(entry.relativePath, config.skipHidden) ||
            !isSupportedMediaExtension(entry.relativePath)) {
            ++progress.skippedCount;
            return true;
        }
        if (progress.discoveredCount >= config.maxItems) {
            progress.limitReached = true;
            progress.notice = "Scan item cap reached (" + std::to_string(config.maxItems) + ").";
            return false;
        }

        ++progress.discoveredCount;
        batch.push_back(entry);
        if (batch.size() >= config.batchWriteSize || batch.size() >= config.maxQueueSize) {
            flushBatch();
        }
        emitProgress(false);
        return !cancelFlag.load(std::memory_order_relaxed);
    });

    if (!cancelFlag.load(std::memory_order_relaxed)) {
        flushBatch();
    } else {
        progress.cancelled = true;
    }

    progress.stage = progress.cancelled ? ScanStage::Cancelled : ScanStage::Completed;
    emitProgress(true);
    return progress;
}

} // namespace aurora::catalog
