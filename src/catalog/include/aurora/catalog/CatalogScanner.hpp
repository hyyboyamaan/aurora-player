#pragma once

#include "aurora/catalog/CatalogRepositories.hpp"
#include "aurora/catalog/MetadataExtractor.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::catalog {

enum class ScanStage : std::uint8_t {
    Idle = 0,
    Walking = 1,
    Probing = 2,
    Writing = 3,
    Completed = 4,
    Cancelled = 5,
};

struct ScannerConfig {
    std::size_t maxDepth{32};
    std::size_t maxItems{100000};
    std::size_t maxQueueSize{1024};
    std::size_t batchWriteSize{250};
    std::size_t probeWorkers{2};
    bool followSymlinks{false};
    bool skipHidden{true};
    std::chrono::milliseconds progressThrottle{50};
};

struct ScannedFileEntry {
    std::string relativePath;
    std::string absoluteOrUri;
    std::int64_t sizeBytes{0};
    std::int64_t mtimeMs{0};
    bool isDirectory{false};
    bool isSymlink{false};
    std::size_t depth{0};
};

struct ScanProgress {
    ScanStage stage{ScanStage::Idle};
    std::size_t discoveredCount{0};
    std::size_t probedCount{0};
    std::size_t writtenCount{0};
    std::size_t skippedCount{0};
    bool cancelled{false};
    bool limitReached{false};
    std::string notice;
};

class IDirectoryWalker {
  public:
    virtual ~IDirectoryWalker() = default;
    /// Enumerates entries under rootUri. Return false from visitor to stop early.
    virtual void walk(std::string_view rootUri, const ScannerConfig& config,
                      const std::function<bool(const ScannedFileEntry&)>& visitor) const = 0;
};

class StdDirectoryWalker final : public IDirectoryWalker {
  public:
    void walk(std::string_view rootUri, const ScannerConfig& config,
              const std::function<bool(const ScannedFileEntry&)>& visitor) const override;
};

class CatalogScanner {
  public:
    using ProgressCallback = std::function<void(const ScanProgress&)>;

    CatalogScanner(aurora::persistence::SqliteDatabase& db, IDirectoryWalker& walker,
                   IMetadataExtractor* extractor = nullptr);

    [[nodiscard]] static bool isSupportedMediaExtension(std::string_view path) noexcept;
    [[nodiscard]] static bool isOsJunkOrHidden(std::string_view relPath, bool skipHidden) noexcept;

    ScanProgress scanRoot(std::int64_t rootId, std::string_view rootUri,
                          const ScannerConfig& config, const std::atomic<bool>& cancelFlag,
                          ProgressCallback onProgress = {});

  private:
    aurora::persistence::SqliteDatabase& db_;
    IDirectoryWalker& walker_;
    IMetadataExtractor* extractor_{nullptr};
};

} // namespace aurora::catalog
