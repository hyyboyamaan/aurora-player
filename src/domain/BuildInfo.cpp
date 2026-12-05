#include "aurora/domain/BuildInfo.hpp"

#ifndef AURORA_VERSION_STRING
#error "AURORA_VERSION_STRING must be defined from the root VERSION file"
#endif

namespace aurora::domain {

std::string_view BuildInfo::appName() noexcept {
    return kAppName;
}

std::string_view BuildInfo::version() noexcept {
    return AURORA_VERSION_STRING;
}

bool BuildInfo::telemetryEnabledByDefault() noexcept {
    return kTelemetryEnabledByDefault;
}

} // namespace aurora::domain
