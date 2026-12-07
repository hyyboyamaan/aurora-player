#include "aurora/domain/settings/Settings.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace aurora::domain::settings;

namespace {

bool containsField(const std::vector<std::string>& list, const std::string& field) {
    return std::find(list.begin(), list.end(), field) != list.end();
}

} // namespace

TEST_CASE("Settings defaults enforce protective privacy and disabled library",
          "[domain][settings_model]") {
    const auto d = Settings::defaults();
    REQUIRE(d.schemaVersion == Settings::kCurrentSchemaVersion);
    REQUIRE(d.playback.defaultVolume == 1.0);
    REQUIRE(d.playback.defaultSpeed == 1.0);
    REQUIRE(d.playback.resumeThresholdMs == 5000);
    REQUIRE(d.ui.theme == ThemeMode::System);
    REQUIRE(d.ui.language == "system");
    REQUIRE_FALSE(d.ui.reducedMotion);
    // Most protective privacy defaults
    REQUIRE_FALSE(d.privacy.recordHistory);
    REQUIRE(d.privacy.requireNetworkConfirmation);
    REQUIRE_FALSE(d.library.enabled);

    const auto roundTrip = Settings::fromJson(Settings::toJson(d));
    REQUIRE_FALSE(roundTrip.jsonMalformed);
    REQUIRE(roundTrip.fallbackFields.empty());
    REQUIRE(roundTrip.settings == d);
}

TEST_CASE("Settings::fromJson falls back safely on invalid, missing, out-of-range, wrong-type, and "
          "unknown fields",
          "[domain][settings_model]") {
    // 1. Malformed JSON returns defaults without throwing
    const auto badJson = Settings::fromJson("{not valid json");
    REQUIRE(badJson.jsonMalformed);
    REQUIRE(badJson.settings == Settings::defaults());
    REQUIRE(containsField(badJson.fallbackFields, "<root>"));

    // 2. Out-of-range, wrong-type, missing, and unknown fields
    const std::string mixed = R"({
        "schemaVersion": 1,
        "telemetryEnabled": true,
        "playback": {
            "defaultVolume": 99.0,
            "defaultSpeed": "fast",
            "extraPb": 123
        },
        "ui": {
            "theme": "neon",
            "language": "",
            "reducedMotion": 1
        },
        "privacy": {
            "recordHistory": true
        }
    })";

    const auto res = Settings::fromJson(mixed);
    REQUIRE_FALSE(res.jsonMalformed);
    // Clamped out-of-range volume
    REQUIRE(res.settings.playback.defaultVolume == PlaybackSettings::kMaxVolume);
    REQUIRE(containsField(res.fallbackFields, "playback.defaultVolume"));
    // Wrong-type speed -> default
    REQUIRE(res.settings.playback.defaultSpeed == PlaybackSettings::kDefaultSpeed);
    REQUIRE(containsField(res.fallbackFields, "playback.defaultSpeed"));
    // Missing resumeThresholdMs -> default
    REQUIRE(res.settings.playback.resumeThresholdMs == PlaybackSettings::kDefaultResumeThresholdMs);
    REQUIRE(containsField(res.fallbackFields, "playback.resumeThresholdMs"));
    // Invalid UI fields -> defaults
    REQUIRE(res.settings.ui.theme == ThemeMode::System);
    REQUIRE(res.settings.ui.language == "system");
    REQUIRE_FALSE(res.settings.ui.reducedMotion);
    // Valid privacy field preserved, missing field defaults to protective true
    REQUIRE(res.settings.privacy.recordHistory);
    REQUIRE(res.settings.privacy.requireNetworkConfirmation);
    // Missing library section -> disabled default
    REQUIRE_FALSE(res.settings.library.enabled);
    REQUIRE(containsField(res.fallbackFields, "library"));
    // Unknown fields tolerated and reported
    REQUIRE(containsField(res.unknownFields, "telemetryEnabled"));
    REQUIRE(containsField(res.unknownFields, "playback.extraPb"));
}

TEST_CASE("Settings::fromJson invokes migration hook for legacy v0 payloads",
          "[domain][settings_model]") {
    const std::string legacyV0 = R"({
        "schemaVersion": 0,
        "legacyVolume": "0.65",
        "legacyTheme": "dark"
    })";

    const auto res =
        Settings::fromJson(legacyV0, [](std::uint32_t fromVer,
                                        const std::map<std::string, std::string, std::less<>>& flat,
                                        Settings::Data& target, std::vector<std::string>&) {
            if (fromVer != 0) {
                return false;
            }
            if (auto it = flat.find("legacyVolume"); it != flat.end() && it->second == "0.65") {
                target.playback.defaultVolume = 0.65;
            }
            if (auto it = flat.find("legacyTheme"); it != flat.end() && it->second == "dark") {
                target.ui.theme = ThemeMode::Dark;
            }
            return true;
        });

    REQUIRE(res.migratedFromOldVersion);
    REQUIRE(res.settings.schemaVersion == Settings::kCurrentSchemaVersion);
    REQUIRE(res.settings.playback.defaultVolume == 0.65);
    REQUIRE(res.settings.ui.theme == ThemeMode::Dark);
}

TEST_CASE("Settings::fromJson validates HighContrast theme and migrates hyphenated legacy value",
          "[domain][settings_model]") {
    auto d = Settings::defaults();
    d.ui.theme = ThemeMode::HighContrast;
    d.ui.reducedMotion = true;

    const auto roundTrip = Settings::fromJson(Settings::toJson(d));
    REQUIRE_FALSE(roundTrip.jsonMalformed);
    REQUIRE(roundTrip.fallbackFields.empty());
    REQUIRE(roundTrip.settings.ui.theme == ThemeMode::HighContrast);
    REQUIRE(roundTrip.settings.ui.reducedMotion);

    const std::string hyphenated = R"({
        "schemaVersion": 1,
        "playback": { "defaultVolume": 1.0, "defaultSpeed": 1.0, "resumeThresholdMs": 5000 },
        "ui": { "theme": "high-contrast", "language": "system", "reducedMotion": true },
        "privacy": { "recordHistory": false, "requireNetworkConfirmation": true },
        "library": { "enabled": false }
    })";
    const auto migrated = Settings::fromJson(hyphenated);
    REQUIRE_FALSE(migrated.jsonMalformed);
    REQUIRE(migrated.fallbackFields.empty());
    REQUIRE(migrated.settings.ui.theme == ThemeMode::HighContrast);
    REQUIRE(migrated.settings.ui.reducedMotion);
}

TEST_CASE("Settings::fromJson validates skip intervals and exactSeek", "[domain][settings_model]") {
    auto d = Settings::defaults();
    REQUIRE(d.playback.skipForwardSeconds == 10);
    REQUIRE(d.playback.skipBackwardSeconds == 10);
    REQUIRE_FALSE(d.playback.exactSeek);

    d.playback.skipForwardSeconds = 30;
    d.playback.skipBackwardSeconds = 5;
    d.playback.exactSeek = true;
    const auto rt = Settings::fromJson(Settings::toJson(d));
    REQUIRE(rt.fallbackFields.empty());
    REQUIRE(rt.settings.playback.skipForwardSeconds == 30);
    REQUIRE(rt.settings.playback.skipBackwardSeconds == 5);
    REQUIRE(rt.settings.playback.exactSeek);

    const std::string bad = R"({
        "schemaVersion": 1,
        "playback": { "skipForwardSeconds": 9999, "skipBackwardSeconds": 0, "exactSeek": "yes" }
    })";
    const auto clamped = Settings::fromJson(bad);
    REQUIRE(clamped.settings.playback.skipForwardSeconds == PlaybackSettings::kMaxSkipSeconds);
    REQUIRE(clamped.settings.playback.skipBackwardSeconds == PlaybackSettings::kMinSkipSeconds);
    REQUIRE_FALSE(clamped.settings.playback.exactSeek);
}
