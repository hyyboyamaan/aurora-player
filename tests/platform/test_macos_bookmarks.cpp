#include "aurora/platform/MacosBookmarks.hpp"

#include <catch2/catch_test_macros.hpp>
#include <string>
#include <unordered_map>

using namespace aurora::platform;

namespace {

class FakeBookmarkBackend final : public IMacosBookmarkBackend {
  public:
    bool failRevoked{false};
    bool markStale{false};
    int startCount{0};
    int stopCount{0};

    std::optional<std::string> createBookmarkBase64(std::string_view path) override {
        return "b64:" + std::string(path);
    }

    BookmarkResolveResult resolveBookmarkBase64(std::string_view bookmarkBase64) override {
        if (failRevoked) {
            BookmarkResolveResult rev;
            rev.status = BookmarkResolveStatus::RevokedOrMissing;
            rev.promptRepick = true;
            return rev;
        }
        const std::string raw(bookmarkBase64);
        const std::string path = raw.starts_with("b64:") ? raw.substr(4) : raw;
        if (markStale) {
            BookmarkResolveResult stale;
            stale.status = BookmarkResolveStatus::StaleRefreshed;
            stale.resolvedPath = path;
            stale.refreshedBookmarkBase64 = "b64:" + path + "#v2";
            return stale;
        }
        BookmarkResolveResult ok;
        ok.status = BookmarkResolveStatus::Ok;
        ok.resolvedPath = path;
        return ok;
    }

    bool startAccessing(std::string_view) override {
        ++startCount;
        return true;
    }

    void stopAccessing(std::string_view) override {
        ++stopCount;
    }
};

} // namespace

TEST_CASE("Slice 076: MacosBookmarkManager create, resolve, stale, revoked, and access balance",
          "[macos_bookmarks]") {
    FakeBookmarkBackend backend;
    MacosBookmarkManager mgr(backend);

    REQUIRE(mgr.registerPath("/Users/alice/Movies/clip.mkv"));
    const std::string persisted = mgr.serializeBookmarks();

    MacosBookmarkManager restored(backend);
    restored.loadSerializedBookmarks(persisted);
    REQUIRE(restored.count() == 1);

    {
        ScopedBookmarkAccess access;
        const auto res = restored.resolveAndAccess("/Users/alice/Movies/clip.mkv", access);
        REQUIRE(res.status == BookmarkResolveStatus::Ok);
        REQUIRE(access.isActive());
        REQUIRE(backend.startCount == 1);
        REQUIRE(backend.stopCount == 0);
    }
    REQUIRE(backend.stopCount == 1);

    backend.markStale = true;
    {
        ScopedBookmarkAccess access;
        const auto stale = restored.resolveAndAccess("/Users/alice/Movies/clip.mkv", access);
        REQUIRE(stale.status == BookmarkResolveStatus::StaleRefreshed);
        REQUIRE(access.isActive());
    }
    REQUIRE(backend.stopCount == 2);

    backend.failRevoked = true;
    ScopedBookmarkAccess revokedAccess;
    const auto rev = restored.resolveAndAccess("/Users/alice/Movies/clip.mkv", revokedAccess);
    REQUIRE(rev.status == BookmarkResolveStatus::RevokedOrMissing);
    REQUIRE(rev.promptRepick);
    REQUIRE(!revokedAccess.isActive());
}
