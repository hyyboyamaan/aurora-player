#pragma once

#include <aurora/domain/errors/Result.hpp>
#include <string>
#include <string_view>

namespace aurora::platform {

struct AuroraUriSettings {
    bool enabled = false;
    bool portableMode = false;
};

struct ParsedAuroraUri {
    std::string targetUrl;
    std::string displayHost;
    bool hasIdnOrHomographRisk = false;
};

[[nodiscard]] bool canRegisterUriScheme(const AuroraUriSettings& settings);

[[nodiscard]] aurora::domain::errors::Result<ParsedAuroraUri>
parseAuroraOpenUri(std::string_view rawUri, const AuroraUriSettings& settings);

} // namespace aurora::platform
