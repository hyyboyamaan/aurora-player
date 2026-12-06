#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <string>
#include <string_view>

namespace aurora::app::storage {

class IFileSystem {
  public:
    virtual ~IFileSystem() = default;

    [[nodiscard]] virtual bool exists(std::string_view path) const noexcept = 0;
    virtual domain::errors::Result<void> ensureDirectory(std::string_view dirPath) = 0;
    [[nodiscard]] virtual domain::errors::Result<std::string>
    readFile(std::string_view path) const = 0;
    virtual domain::errors::Result<void> writeTempAndSync(std::string_view tempPath,
                                                          std::string_view content) = 0;
    virtual domain::errors::Result<void> renameFile(std::string_view fromPath,
                                                    std::string_view toPath) = 0;
    virtual domain::errors::Result<void> copyFile(std::string_view fromPath,
                                                  std::string_view toPath) = 0;
    virtual domain::errors::Result<void> removeFile(std::string_view path) = 0;
    virtual domain::errors::Result<void> removeDirectoryRecursive(std::string_view dirPath) = 0;
};

} // namespace aurora::app::storage
