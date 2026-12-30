#pragma once

#include "aurora/catalog/CatalogRepositories.hpp"
#include "aurora/domain/errors/Result.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::catalog {

struct LibraryRootAddRequest {
    std::int32_t kind{0};
    std::string rootUri;
    std::string displayName;
    bool consentAccepted{false};
    std::int64_t nowMs{0};
};

struct LibraryRootRemoveOptions {
    bool keepWatchHistory{false};
};

class IRootPathValidator {
  public:
    virtual ~IRootPathValidator() = default;
    [[nodiscard]] virtual bool existsAndReadable(std::string_view rootUri) const = 0;
    [[nodiscard]] virtual bool isSystemDirectory(std::string_view rootUri) const = 0;
    [[nodiscard]] virtual std::string normalizeForComparison(std::string_view rootUri) const = 0;
};

class StdRootPathValidator final : public IRootPathValidator {
  public:
    [[nodiscard]] bool existsAndReadable(std::string_view rootUri) const override;
    [[nodiscard]] bool isSystemDirectory(std::string_view rootUri) const override;
    [[nodiscard]] std::string normalizeForComparison(std::string_view rootUri) const override;
};

class LibraryRoots {
  public:
    using CancelScanCallback = std::function<void(std::int64_t rootId)>;
    using StopAllCallback = std::function<void()>;

    LibraryRoots(aurora::persistence::SqliteDatabase& db, IRootPathValidator& validator,
                 CancelScanCallback onCancelScan = {}, StopAllCallback onStopAll = {});

    [[nodiscard]] static std::string consentNotice();

    [[nodiscard]] domain::errors::Result<std::int64_t>
    addRoot(const LibraryRootAddRequest& request);

    domain::errors::Result<void> removeRoot(std::int64_t rootId,
                                            const LibraryRootRemoveOptions& options = {});

    domain::errors::Result<void> setRootEnabled(std::int64_t rootId, bool enabled);
    [[nodiscard]] domain::errors::Result<std::vector<LibraryRootRecord>> listRoots() const;
    [[nodiscard]] domain::errors::Result<bool> isRootAvailable(std::int64_t rootId) const;

    void setLibraryEnabled(bool enabled);
    [[nodiscard]] bool libraryEnabled() const noexcept {
        return libraryEnabled_;
    }

  private:
    [[nodiscard]] bool isNestedPath(std::string_view normA, std::string_view normB) const noexcept;

    aurora::persistence::SqliteDatabase& db_;
    SqliteLibraryRootRepository rootRepo_;
    IRootPathValidator& validator_;
    CancelScanCallback onCancelScan_;
    StopAllCallback onStopAll_;
    bool libraryEnabled_{true};
};

} // namespace aurora::catalog
