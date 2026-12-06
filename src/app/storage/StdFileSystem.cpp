#include "aurora/app/storage/StdFileSystem.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace aurora::app::storage {

namespace fs = std::filesystem;
using namespace aurora::domain::errors;

bool StdFileSystem::exists(std::string_view path) const noexcept {
    std::error_code ec;
    return fs::exists(fs::path(path), ec);
}

Result<void> StdFileSystem::ensureDirectory(std::string_view dirPath) {
    std::error_code ec;
    fs::create_directories(fs::path(dirPath), ec);
    if (ec) {
        return Result<void>::err(makeError(ErrorCode::FileWriteFailed, "error.storage.mkdir_failed",
                                           "failed to create config directory"));
    }
    return Result<void>::ok();
}

Result<std::string> StdFileSystem::readFile(std::string_view path) const {
    std::ifstream in(fs::path(path), std::ios::binary);
    if (!in) {
        return Result<std::string>::err(makeError(ErrorCode::FileReadFailed,
                                                  "error.storage.read_failed",
                                                  "failed to open file for reading"));
    }
    std::ostringstream oss;
    oss << in.rdbuf();
    if (in.bad()) {
        return Result<std::string>::err(makeError(ErrorCode::FileReadFailed,
                                                  "error.storage.read_failed",
                                                  "stream error while reading file"));
    }
    return Result<std::string>::ok(oss.str());
}

Result<void> StdFileSystem::writeTempAndSync(std::string_view tempPath, std::string_view content) {
    const std::string pathStr(tempPath);
    std::FILE* fp = std::fopen(pathStr.c_str(), "wb");
    if (!fp) {
        return Result<void>::err(makeError(ErrorCode::FileWriteFailed, "error.storage.write_failed",
                                           "failed to open temp file for writing"));
    }

    const std::size_t written = std::fwrite(content.data(), 1, content.size(), fp);
    const int flushRes = std::fflush(fp);
    int syncRes = 0;
#ifdef _WIN32
    syncRes = _commit(_fileno(fp));
#else
    syncRes = ::fsync(fileno(fp));
#endif
    const int closeRes = std::fclose(fp);

    if (written != content.size() || flushRes != 0 || syncRes != 0 || closeRes != 0) {
        return Result<void>::err(makeError(ErrorCode::FileWriteFailed, "error.storage.sync_failed",
                                           "failed to write and fsync temp settings file"));
    }
    return Result<void>::ok();
}

Result<void> StdFileSystem::renameFile(std::string_view fromPath, std::string_view toPath) {
    std::error_code ec;
    fs::rename(fs::path(fromPath), fs::path(toPath), ec);
    if (ec) {
        return Result<void>::err(makeError(ErrorCode::FileWriteFailed,
                                           "error.storage.rename_failed",
                                           "failed to atomically rename file"));
    }
    return Result<void>::ok();
}

Result<void> StdFileSystem::copyFile(std::string_view fromPath, std::string_view toPath) {
    std::error_code ec;
    fs::copy_file(fs::path(fromPath), fs::path(toPath), fs::copy_options::overwrite_existing, ec);
    if (ec) {
        return Result<void>::err(makeError(ErrorCode::FileWriteFailed, "error.storage.copy_failed",
                                           "failed to copy backup file"));
    }
    return Result<void>::ok();
}

Result<void> StdFileSystem::removeFile(std::string_view path) {
    std::error_code ec;
    fs::remove(fs::path(path), ec);
    if (ec) {
        return Result<void>::err(makeError(ErrorCode::FileWriteFailed,
                                           "error.storage.remove_failed", "failed to remove file"));
    }
    return Result<void>::ok();
}

Result<void> StdFileSystem::removeDirectoryRecursive(std::string_view dirPath) {
    std::error_code ec;
    fs::remove_all(fs::path(dirPath), ec);
    if (ec) {
        return Result<void>::err(makeError(ErrorCode::FileWriteFailed,
                                           "error.storage.remove_dir_failed",
                                           "failed to remove app data directory"));
    }
    return Result<void>::ok();
}

} // namespace aurora::app::storage
