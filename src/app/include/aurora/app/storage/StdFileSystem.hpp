#pragma once

#include "aurora/app/storage/IFileSystem.hpp"

namespace aurora::app::storage {

class StdFileSystem final : public IFileSystem {
  public:
    [[nodiscard]] bool exists(std::string_view path) const noexcept override;
    domain::errors::Result<void> ensureDirectory(std::string_view dirPath) override;
    [[nodiscard]] domain::errors::Result<std::string>
    readFile(std::string_view path) const override;
    domain::errors::Result<void> writeTempAndSync(std::string_view tempPath,
                                                  std::string_view content) override;
    domain::errors::Result<void> renameFile(std::string_view fromPath,
                                            std::string_view toPath) override;
    domain::errors::Result<void> copyFile(std::string_view fromPath,
                                          std::string_view toPath) override;
    domain::errors::Result<void> removeFile(std::string_view path) override;
    domain::errors::Result<void> removeDirectoryRecursive(std::string_view dirPath) override;
};

} // namespace aurora::app::storage
