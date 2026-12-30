#include "aurora/app/UserThemeLoader.hpp"

#include <catch2/catch_test_macros.hpp>
#include <string>

namespace {

using namespace aurora::app;

} // namespace

TEST_CASE("Slice 176: Data-only user themes, contrast gate, and density", "[user_themes]") {
    const std::string validJson = R"({
  "version": 1,
  "name": "Midnight Blue",
  "accent": "#60A5FA",
  "surface": "#0F172A",
  "surfaceVariant": "#1E293B",
  "onSurface": "#F8FAFC",
  "density": "compact"
})";

    auto ok = parseAndValidateUserTheme(validJson);
    REQUIRE(ok.isOk());
    REQUIRE(ok.value().name == "Midnight Blue");
    REQUIRE(ok.value().density == ThemeDensity::Compact);
    REQUIRE(densityMultiplier(ok.value().density) == 0.8);

    // High-contrast lock
    REQUIRE(parseAndValidateUserTheme(validJson, true).isErr());

    // Low-contrast rejected
    const std::string lowContrast = R"({
  "version": 1,
  "name": "Unreadable",
  "surface": "#111111",
  "onSurface": "#222222"
})";
    REQUIRE(parseAndValidateUserTheme(lowContrast).isErr());

    // Unsafe URL / QML rejected
    const std::string hostile = R"({
  "version": 1,
  "name": "Evil",
  "surface": "#0F172A",
  "onSurface": "#F8FAFC",
  "url": "https://evil.example.com/skin.qml"
})";
    REQUIRE(parseAndValidateUserTheme(hostile).isErr());

    // Huge / unsupported version rejected
    REQUIRE(parseAndValidateUserTheme(std::string(kMaxThemeJsonBytes + 10, ' ')).isErr());
    REQUIRE(parseAndValidateUserTheme(R"({"version":99,"name":"Future"})").isErr());

    UserThemeStore store;
    REQUIRE(store.addTheme(ok.value()).isOk());
    REQUIRE(store.removeTheme("Midnight Blue"));
}
