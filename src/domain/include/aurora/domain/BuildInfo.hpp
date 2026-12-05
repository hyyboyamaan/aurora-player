#pragma once

#include <string_view>

namespace aurora::domain {

struct BuildInfo {
    static constexpr std::string_view kAppName = "Aurora Player";
    static constexpr bool kTelemetryEnabledByDefault = false;

    static std::string_view appName() noexcept;
    static std::string_view version() noexcept;
    static bool telemetryEnabledByDefault() noexcept;
};

} // namespace aurora::domain
