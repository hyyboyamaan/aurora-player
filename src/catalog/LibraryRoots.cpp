#include "aurora/catalog/LibraryRoots.hpp"

#include "aurora/persistence/SqliteDatabase.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <system_error>

namespace aurora::catalog {
namespace {

using aurora::domain::errors::Error;
using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::Result;

std::string toLowerAscii(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

} // namespace

bool StdRootPathValidator::existsAndReadable(std::string_view rootUri) const {
    if (rootUri.empty()) {
        return false;
    }
    std::error_code ec;
    const std::filesystem::path p(rootUri);
    return std::filesystem::exists(p, ec) && std::filesystem::is_directory(p, ec);
}

bool StdRootPathValidator::isSystemDirectory(std::string_view rootUri) const {
    const std::string norm = normalizeForComparison(rootUri);
    if (norm.empty() || norm == "/") {
        return true;
    }
    static constexpr std::string_view kForbidden[] = {
        "/bin",
        "/boot",
        "/dev",
        "/etc",
        "/lib",
        "/lib64",
        "/proc",
        "/root",
        "/run",
        "/sbin",
        "/sys",
        "/usr",
        "/var",
        "/system",
        "c:/windows",
        "c:/program files",
        "c:/program files (x86)",
    };
    const std::string lower = toLowerAscii(norm);
    for (const auto& sys : kForbidden) {
        if (lower == sys || lower.starts_with(std::string(sys) + "/")) {
            return true;
        }
    }
    return false;
}

std::string StdRootPathValidator::normalizeForComparison(std::string_view rootUri) const {
    std::string s(rootUri);
    std::replace(s.begin(), s.end(), '\\', '/');
    while (s.size() > 1 && s.back() == '/') {
        s.pop_back();
    }
    return s;
}

LibraryRoots::LibraryRoots(aurora::persistence::SqliteDatabase& db, IRootPathValidator& validator,
                           CancelScanCallback onCancelScan, StopAllCallback onStopAll)
    : db_(db), rootRepo_(db), validator_(validator), onCancelScan_(std::move(onCancelScan)),
      onStopAll_(std::move(onStopAll)) {}

std::string LibraryRoots::consentNotice() {
    return "Aurora Player will only scan folders you explicitly add. It reads media filenames, "
           "durations, and embedded metadata, and stores them locally in your private catalog "
           "database. Nothing is uploaded, and removing a folder deletes its catalog entries.";
}

bool LibraryRoots::isNestedPath(std::string_view normA, std::string_view normB) const noexcept {
    const std::string a = toLowerAscii(normA);
    const std::string b = toLowerAscii(normB);
    if (a == b) {
        return true;
    }
    if (a.size() < b.size() && b.starts_with(a) && (a == "/" || b[a.size()] == '/')) {
        return true;
    }
    if (b.size() < a.size() && a.starts_with(b) && (b == "/" || a[b.size()] == '/')) {
        return true;
    }
    return false;
}

Result<std::int64_t> LibraryRoots::addRoot(const LibraryRootAddRequest& request) {
    if (!request.consentAccepted) {
        return Result<std::int64_t>::err(
            Error{ErrorCode::PlatformPermissionDenied,
                  "User consent is required before adding a library folder"});
    }
    if (validator_.isSystemDirectory(request.rootUri)) {
        return Result<std::int64_t>::err(
            Error{ErrorCode::FilePermissionDenied, "System directories cannot be added"});
    }
    if (!validator_.existsAndReadable(request.rootUri)) {
        return Result<std::int64_t>::err(
            Error{ErrorCode::FileNotFound, "Folder does not exist or is not readable"});
    }

    const std::string normNew = validator_.normalizeForComparison(request.rootUri);
    auto existingRes = rootRepo_.listAll();
    if (existingRes.isErr()) {
        return Result<std::int64_t>::err(existingRes.error());
    }
    for (const auto& existing : existingRes.value()) {
        const std::string normExisting = validator_.normalizeForComparison(existing.rootUri);
        if (isNestedPath(normNew, normExisting)) {
            return Result<std::int64_t>::err(
                Error{ErrorCode::ConfigurationInvalid,
                      "Nested or duplicate library folders are not allowed"});
        }
    }

    return rootRepo_.insert(LibraryRootRecord{
        0,
        request.kind,
        normNew,
        request.displayName.empty() ? normNew : request.displayName,
        true,
        request.nowMs,
        request.nowMs,
    });
}

Result<void> LibraryRoots::removeRoot(std::int64_t rootId,
                                      const LibraryRootRemoveOptions& options) {
    if (onCancelScan_) {
        onCancelScan_(rootId);
    }

    aurora::persistence::SqliteTransaction txn(db_);
    if (auto b = txn.begin(); b.isErr()) {
        return b;
    }

    if (options.keepWatchHistory) {
        // Detach items that have watch_state so watch history survives root deletion,
        // while still removing un-watched catalog items.
        auto stmtRes =
            db_.prepare("UPDATE media_item SET root_id = NULL "
                        "WHERE root_id = ?1 AND EXISTS ("
                        "SELECT 1 FROM watch_state WHERE watch_state.media_id = media_item.id);");
        if (stmtRes.isErr()) {
            return Result<void>::err(stmtRes.error());
        }
        if (auto bindRes = stmtRes.value().bindInt64(1, rootId); bindRes.isErr()) {
            return bindRes;
        }
        if (auto st = stmtRes.value().step(); st.isErr()) {
            return Result<void>::err(st.error());
        }
    }

    if (auto rem = rootRepo_.removeById(rootId); rem.isErr()) {
        return rem;
    }
    return txn.commit();
}

Result<void> LibraryRoots::setRootEnabled(std::int64_t rootId, bool enabled) {
    if (!enabled && onCancelScan_) {
        onCancelScan_(rootId);
    }
    auto stmtRes = db_.prepare("UPDATE library_root SET enabled = ?1 WHERE id = ?2;");
    if (stmtRes.isErr()) {
        return Result<void>::err(stmtRes.error());
    }
    if (auto r = stmtRes.value().bindInt64(1, enabled ? 1 : 0); r.isErr()) {
        return r;
    }
    if (auto r = stmtRes.value().bindInt64(2, rootId); r.isErr()) {
        return r;
    }
    auto st = stmtRes.value().step();
    if (st.isErr()) {
        return Result<void>::err(st.error());
    }
    return Result<void>::ok();
}

Result<std::vector<LibraryRootRecord>> LibraryRoots::listRoots() const {
    return rootRepo_.listAll();
}

Result<bool> LibraryRoots::isRootAvailable(std::int64_t rootId) const {
    auto rootsRes = rootRepo_.listAll();
    if (rootsRes.isErr()) {
        return Result<bool>::err(rootsRes.error());
    }
    for (const auto& r : rootsRes.value()) {
        if (r.id == rootId) {
            return Result<bool>::ok(validator_.existsAndReadable(r.rootUri));
        }
    }
    return Result<bool>::ok(false);
}

void LibraryRoots::setLibraryEnabled(bool enabled) {
    libraryEnabled_ = enabled;
    if (!enabled && onStopAll_) {
        onStopAll_();
    }
}

} // namespace aurora::catalog
