#include "aurora/app/playback/DropProcessor.hpp"

#include "aurora/app/playback/MediaFileFilters.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <unordered_set>

namespace aurora::app::playback {

namespace {

std::string canonicalDirKey(const std::filesystem::path& p) {
    std::error_code ec;
    const auto canon = std::filesystem::weakly_canonical(p, ec);
    if (ec) {
        const auto u8 = p.u8string();
        return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
    }
    const auto u8 = canon.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

void collectFolderRecursive(const std::filesystem::path& dir, std::size_t depth,
                            const DropLimits& limits, const std::atomic<bool>* cancelFlag,
                            std::unordered_set<std::string>& visitedDirs,
                            std::vector<std::string>& outMedia, std::size_t& processedEntries,
                            DropBatchResult& result, const DropProgressCallback& onProgress) {
    if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed)) {
        result.cancelled = true;
        return;
    }
    if (depth > limits.maxRecursionDepth || outMedia.size() >= limits.maxFolderFiles) {
        if (outMedia.size() >= limits.maxFolderFiles) {
            result.truncatedByCap = true;
        }
        return;
    }

    const std::string key = canonicalDirKey(dir);
    if (key.size() > limits.maxPathLength) {
        ++result.rejectedLongPathCount;
        return;
    }
    if (!visitedDirs.insert(key).second) {
        // Symlink or junction loop detected; skip safely without hanging.
        return;
    }

    std::error_code ec;
    std::filesystem::directory_iterator it(
        dir, std::filesystem::directory_options::skip_permission_denied, ec);
    if (ec) {
        if (ec == std::errc::permission_denied) {
            ++result.permissionDeniedCount;
        }
        return;
    }

    std::vector<std::filesystem::path> subdirs;
    std::vector<std::string> localFiles;

    for (const auto& entry : it) {
        if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed)) {
            result.cancelled = true;
            return;
        }
        ++processedEntries;
        if (onProgress && (processedEntries % 16 == 0)) {
            onProgress(processedEntries, outMedia.size());
        }

        const auto u8 = entry.path().u8string();
        const std::string pathStr(reinterpret_cast<const char*>(u8.data()), u8.size());
        if (pathStr.size() > limits.maxPathLength) {
            ++result.rejectedLongPathCount;
            continue;
        }

        std::error_code typeEc;
        const auto status = entry.symlink_status(typeEc);
        if (typeEc) {
            continue;
        }

        if (std::filesystem::is_symlink(status)) {
            // Do not traverse directory symlinks to prevent symlink loops.
            std::error_code targetEc;
            if (entry.is_directory(targetEc)) {
                continue;
            }
        }

        std::error_code dirEc;
        if (entry.is_directory(dirEc) && !dirEc) {
            subdirs.push_back(entry.path());
            continue;
        }

        std::error_code regEc;
        if (entry.is_regular_file(regEc) && !regEc) {
            if (isSupportedMediaExtension(pathStr)) {
                localFiles.push_back(pathStr);
            }
        }
    }

    std::sort(localFiles.begin(), localFiles.end(),
              [](const std::string& a, const std::string& b) { return naturalLess(a, b); });
    for (auto& f : localFiles) {
        if (outMedia.size() >= limits.maxFolderFiles) {
            result.truncatedByCap = true;
            return;
        }
        outMedia.push_back(std::move(f));
    }

    std::sort(subdirs.begin(), subdirs.end(), [](const auto& a, const auto& b) {
        const auto ua = a.filename().u8string();
        const auto ub = b.filename().u8string();
        return naturalLess(std::string_view(reinterpret_cast<const char*>(ua.data()), ua.size()),
                           std::string_view(reinterpret_cast<const char*>(ub.data()), ub.size()));
    });

    for (const auto& sub : subdirs) {
        if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed)) {
            result.cancelled = true;
            return;
        }
        if (outMedia.size() >= limits.maxFolderFiles) {
            result.truncatedByCap = true;
            return;
        }
        collectFolderRecursive(sub, depth + 1, limits, cancelFlag, visitedDirs, outMedia,
                               processedEntries, result, onProgress);
    }
}

} // namespace

DropBatchResult processDroppedLocalPaths(const std::vector<std::string>& localPaths,
                                         const DropLimits& limits,
                                         const std::atomic<bool>* cancelFlag,
                                         const DropProgressCallback& onProgress) {
    DropBatchResult result;
    std::unordered_set<std::string> visitedDirs;
    std::size_t processedEntries = 0;

    const std::size_t count = std::min(localPaths.size(), limits.maxDroppedUrls);
    if (localPaths.size() > limits.maxDroppedUrls) {
        result.truncatedByCap = true;
    }

    for (std::size_t i = 0; i < count; ++i) {
        if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed)) {
            result.cancelled = true;
            break;
        }

        const std::string& path = localPaths[i];
        ++processedEntries;
        if (onProgress) {
            onProgress(processedEntries, result.mediaPaths.size());
        }

        if (path.empty()) {
            ++result.missingCount;
            continue;
        }
        if (path.size() > limits.maxPathLength) {
            ++result.rejectedLongPathCount;
            continue;
        }

        const std::filesystem::path fsPath{std::u8string(path.begin(), path.end())};
        std::error_code ec;
        const bool exists = std::filesystem::exists(fsPath, ec);
        if (ec) {
            if (ec == std::errc::permission_denied) {
                ++result.permissionDeniedCount;
            } else {
                ++result.missingCount;
            }
            continue;
        }
        if (!exists) {
            ++result.missingCount;
            continue;
        }

        if (std::filesystem::is_directory(fsPath, ec) && !ec) {
            std::vector<std::string> folderMedia;
            collectFolderRecursive(fsPath, 0, limits, cancelFlag, visitedDirs, folderMedia,
                                   processedEntries, result, onProgress);
            if (result.cancelled) {
                break;
            }
            for (auto& m : folderMedia) {
                if (result.mediaPaths.size() >= limits.maxFolderFiles) {
                    result.truncatedByCap = true;
                    break;
                }
                result.mediaPaths.push_back(std::move(m));
            }
            continue;
        }

        const MediaFileKind kind = classifyMediaExtension(path);
        if (kind == MediaFileKind::Unknown) {
            ++result.unsupportedFormatCount;
            continue;
        }

        std::ifstream probe(fsPath, std::ios::binary);
        if (!probe.is_open()) {
            ++result.permissionDeniedCount;
            continue;
        }

        if (kind == MediaFileKind::Subtitle) {
            result.subtitlePaths.push_back(path);
        } else {
            result.mediaPaths.push_back(path);
        }
    }

    if (onProgress) {
        onProgress(processedEntries, result.mediaPaths.size());
    }
    return result;
}

} // namespace aurora::app::playback
