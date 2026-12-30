#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::domain::security {

struct PathValidationOptions final {
    bool allowAbsolute{true};
    bool allowWindowsDrive{true};
    bool allowUnc{false};
    bool allowSymlink{false};
    std::size_t maxLength{4096};
};

struct UrlValidationOptions final {
    std::vector<std::string> allowedSchemes{"http", "https"};
    bool allowUserInfo{false};
    bool allowPrivateHosts{true};
    std::size_t maxLength{4096};
};

struct UrlDisplaySafety final {
    std::string displayHost;
    bool hasIdnOrHomographRisk{false};
};

struct ArchiveEntryLimits final {
    std::uint64_t maxFileBytes{8ULL * 1024ULL * 1024ULL};
    std::uint64_t maxCompressionRatio{20ULL};
    bool allowSymlinks{false};
};

[[nodiscard]] errors::Result<std::string> validateSafePath(std::string_view path,
                                                           const PathValidationOptions& opts = {},
                                                           bool isSymlink = false);

[[nodiscard]] errors::Result<std::string> validateSafeUrl(std::string_view url,
                                                          const UrlValidationOptions& opts = {});

[[nodiscard]] UrlDisplaySafety inspectUrlDisplaySafety(std::string_view url);

[[nodiscard]] errors::Result<void> validateArchiveEntry(std::string_view entryPath,
                                                        std::uint64_t uncompressedSize,
                                                        std::uint64_t compressedSize,
                                                        bool isSymlink = false,
                                                        const ArchiveEntryLimits& limits = {});

} // namespace aurora::domain::security
