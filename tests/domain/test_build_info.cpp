#include "aurora/domain/BuildInfo.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("BuildInfo exposes non-empty version and telemetry disabled by default", "[domain]") {
    using aurora::domain::BuildInfo;

    REQUIRE(BuildInfo::appName() == "Aurora Player");
    REQUIRE(!BuildInfo::version().empty());
    REQUIRE(BuildInfo::version() == "0.1.0");
    REQUIRE_FALSE(BuildInfo::telemetryEnabledByDefault());
}
