#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/media/MediaLocator.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace aurora::app {

enum class FileOpenMode : std::uint8_t {
    SingleMedia = 0,
    MultipleMedia = 1,
    Subtitle = 2,
    Folder = 3,
};

class IFileOpener {
  public:
    using OpenCallback =
        std::function<void(domain::errors::Result<std::vector<domain::media::MediaLocator>>)>;

    virtual ~IFileOpener() = default;

    virtual void setInitialDirectory(std::string directory) {
        (void)directory;
    }
    [[nodiscard]] virtual std::string lastDirectory() const {
        return {};
    }

    virtual void openFiles(FileOpenMode mode, OpenCallback onDone) = 0;
};

} // namespace aurora::app
