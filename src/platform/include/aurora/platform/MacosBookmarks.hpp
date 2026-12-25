#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace aurora::platform {

enum class BookmarkResolveStatus : std::uint8_t {
    Ok = 0,
    StaleRefreshed = 1,
    RevokedOrMissing = 2
};

struct BookmarkResolveResult {
    BookmarkResolveStatus status{BookmarkResolveStatus::RevokedOrMissing};
    std::string resolvedPath;
    std::string refreshedBookmarkBase64;
    bool promptRepick{false};
};

class IMacosBookmarkBackend {
  public:
    virtual ~IMacosBookmarkBackend() = default;
    [[nodiscard]] virtual std::optional<std::string>
    createBookmarkBase64(std::string_view path) = 0;
    [[nodiscard]] virtual BookmarkResolveResult
    resolveBookmarkBase64(std::string_view bookmarkBase64) = 0;
    virtual bool startAccessing(std::string_view resolvedPath) = 0;
    virtual void stopAccessing(std::string_view resolvedPath) = 0;
};

class ScopedBookmarkAccess final {
  public:
    ScopedBookmarkAccess() = default;
    ScopedBookmarkAccess(IMacosBookmarkBackend* backend, std::string path);
    ~ScopedBookmarkAccess();

    ScopedBookmarkAccess(const ScopedBookmarkAccess&) = delete;
    ScopedBookmarkAccess& operator=(const ScopedBookmarkAccess&) = delete;
    ScopedBookmarkAccess(ScopedBookmarkAccess&& other) noexcept;
    ScopedBookmarkAccess& operator=(ScopedBookmarkAccess&& other) noexcept;

    [[nodiscard]] bool isActive() const noexcept {
        return active_;
    }
    [[nodiscard]] const std::string& path() const noexcept {
        return path_;
    }

  private:
    void release();

    IMacosBookmarkBackend* backend_{nullptr};
    std::string path_;
    bool active_{false};
};

class MacosBookmarkManager {
  public:
    explicit MacosBookmarkManager(IMacosBookmarkBackend& backend) : backend_(backend) {}

    bool registerPath(std::string_view path);
    [[nodiscard]] BookmarkResolveResult resolveAndAccess(std::string_view path,
                                                         ScopedBookmarkAccess& outAccess);
    [[nodiscard]] std::string serializeBookmarks() const;
    void loadSerializedBookmarks(std::string_view serialized);
    [[nodiscard]] std::size_t count() const noexcept {
        return bookmarks_.size();
    }

  private:
    IMacosBookmarkBackend& backend_;
    std::unordered_map<std::string, std::string> bookmarks_;
};

} // namespace aurora::platform
