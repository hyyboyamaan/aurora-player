#pragma once

#include <atomic>
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::app::playback {

/// Configurable safety limits for drag-and-drop processing.
struct DropLimits {
    std::size_t maxDroppedUrls{256};
    std::size_t maxFolderFiles{500};
    std::size_t maxRecursionDepth{8};
    std::size_t maxPathLength{4096};
};

/// Behavior matrix for dropped local items:
/// - Single media file -> open & play immediately.
/// - Multiple media files -> play first (or enqueue all if playFirstEnqueueRest == false),
///   enqueue remaining items in order.
/// - Subtitle file (.srt, .ass, .ssa, .vtt, .sub) while Playing/Paused -> load as external
///   subtitle; if Idle, report a recoverable inline message.
/// - Folder -> recursively enumerate supported media files (up to maxRecursionDepth and
///   maxFolderFiles, skipping symlink loops and unreadable entries), sorted naturally, then
///   play first + enqueue rest.
/// - Non-file: URLs / malformed inputs -> rejected safely with no network fetch.
struct DropBatchResult {
    std::vector<std::string> mediaPaths{};
    std::vector<std::string> subtitlePaths{};
    std::size_t rejectedSchemeCount{0};
    std::size_t rejectedLongPathCount{0};
    std::size_t missingCount{0};
    std::size_t permissionDeniedCount{0};
    std::size_t unsupportedFormatCount{0};
    bool truncatedByCap{false};
    bool cancelled{false};
};

using DropProgressCallback =
    std::function<void(std::size_t processedEntries, std::size_t mediaFound)>;

/// Processes validated local filesystem paths (files and folders) off the UI thread with
/// depth/item caps, symlink-loop protection, unreadable-entry resilience, and cancellation.
[[nodiscard]] DropBatchResult
processDroppedLocalPaths(const std::vector<std::string>& localPaths, const DropLimits& limits = {},
                         const std::atomic<bool>* cancelFlag = nullptr,
                         const DropProgressCallback& onProgress = {});

} // namespace aurora::app::playback
