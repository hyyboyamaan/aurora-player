#include "aurora/platform/MacosBookmarks.hpp"

#include <sstream>
#include <utility>

namespace aurora::platform {

ScopedBookmarkAccess::ScopedBookmarkAccess(IMacosBookmarkBackend* backend, std::string path)
    : backend_(backend), path_(std::move(path)) {
    if (backend_ != nullptr && !path_.empty()) {
        active_ = backend_->startAccessing(path_);
    }
}

ScopedBookmarkAccess::~ScopedBookmarkAccess() {
    release();
}

ScopedBookmarkAccess::ScopedBookmarkAccess(ScopedBookmarkAccess&& other) noexcept
    : backend_(other.backend_), path_(std::move(other.path_)), active_(other.active_) {
    other.backend_ = nullptr;
    other.active_ = false;
}

ScopedBookmarkAccess& ScopedBookmarkAccess::operator=(ScopedBookmarkAccess&& other) noexcept {
    if (this != &other) {
        release();
        backend_ = other.backend_;
        path_ = std::move(other.path_);
        active_ = other.active_;
        other.backend_ = nullptr;
        other.active_ = false;
    }
    return *this;
}

void ScopedBookmarkAccess::release() {
    if (active_ && backend_ != nullptr && !path_.empty()) {
        backend_->stopAccessing(path_);
    }
    active_ = false;
    backend_ = nullptr;
}

bool MacosBookmarkManager::registerPath(std::string_view path) {
    if (path.empty()) {
        return false;
    }
    const auto b64 = backend_.createBookmarkBase64(path);
    if (!b64.has_value() || b64->empty()) {
        return false;
    }
    bookmarks_[std::string(path)] = *b64;
    return true;
}

BookmarkResolveResult MacosBookmarkManager::resolveAndAccess(std::string_view path,
                                                             ScopedBookmarkAccess& outAccess) {
    const auto it = bookmarks_.find(std::string(path));
    if (it == bookmarks_.end()) {
        BookmarkResolveResult missing;
        missing.status = BookmarkResolveStatus::RevokedOrMissing;
        missing.promptRepick = true;
        return missing;
    }
    auto res = backend_.resolveBookmarkBase64(it->second);
    if (res.status == BookmarkResolveStatus::RevokedOrMissing) {
        res.promptRepick = true;
        return res;
    }
    if (res.status == BookmarkResolveStatus::StaleRefreshed &&
        !res.refreshedBookmarkBase64.empty()) {
        it->second = res.refreshedBookmarkBase64;
    }
    outAccess = ScopedBookmarkAccess(&backend_, res.resolvedPath);
    return res;
}

std::string MacosBookmarkManager::serializeBookmarks() const {
    std::ostringstream oss;
    for (const auto& [k, v] : bookmarks_) {
        oss << k << '\t' << v << '\n';
    }
    return oss.str();
}

void MacosBookmarkManager::loadSerializedBookmarks(std::string_view serialized) {
    bookmarks_.clear();
    std::istringstream iss{std::string(serialized)};
    std::string line;
    while (std::getline(iss, line)) {
        const auto tab = line.find('\t');
        if (tab == std::string::npos || tab == 0) {
            continue;
        }
        bookmarks_[line.substr(0, tab)] = line.substr(tab + 1);
    }
}

} // namespace aurora::platform
