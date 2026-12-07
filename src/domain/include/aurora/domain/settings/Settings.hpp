#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::domain::settings {

enum class ThemeMode : std::uint8_t {
    System = 0,
    Light = 1,
    Dark = 2,
    HighContrast = 3,
};

[[nodiscard]] constexpr std::string_view toString(ThemeMode mode) noexcept {
    switch (mode) {
    case ThemeMode::System:
        return "system";
    case ThemeMode::Light:
        return "light";
    case ThemeMode::Dark:
        return "dark";
    case ThemeMode::HighContrast:
        return "highContrast";
    }
    return "system";
}

struct PlaybackSettings {
    static constexpr double kMinVolume = 0.0;
    static constexpr double kMaxVolume = 1.5;
    static constexpr double kDefaultVolume = 1.0;

    static constexpr double kMinSpeed = 0.25;
    static constexpr double kMaxSpeed = 4.0;
    static constexpr double kDefaultSpeed = 1.0;

    static constexpr std::int64_t kMinResumeThresholdMs = 0;
    static constexpr std::int64_t kMaxResumeThresholdMs = 3600000;
    static constexpr std::int64_t kDefaultResumeThresholdMs = 5000;

    static constexpr std::int64_t kMinSkipSeconds = 1;
    static constexpr std::int64_t kMaxSkipSeconds = 300;
    static constexpr std::int64_t kDefaultSkipSeconds = 10;

    double defaultVolume{kDefaultVolume};
    double defaultSpeed{kDefaultSpeed};
    std::int64_t resumeThresholdMs{kDefaultResumeThresholdMs};
    std::int64_t skipForwardSeconds{kDefaultSkipSeconds};
    std::int64_t skipBackwardSeconds{kDefaultSkipSeconds};
    bool exactSeek{false};

    bool operator==(const PlaybackSettings&) const = default;
};

struct UiSettings {
    ThemeMode theme{ThemeMode::System};
    std::string language{"system"};
    bool reducedMotion{false};

    bool operator==(const UiSettings&) const = default;
};

/// Privacy defaults are the most protective:
/// - No telemetry setting exists at all.
/// - Local playback history is OFF by default (opt-in).
/// - Network stream opening requires explicit user confirmation by default.
struct PrivacySettings {
    bool recordHistory{false};
    bool requireNetworkConfirmation{true};

    bool operator==(const PrivacySettings&) const = default;
};

struct LibrarySettings {
    bool enabled{false};

    bool operator==(const LibrarySettings&) const = default;
};

struct SettingsLoadResult {
    struct SettingsData {
        std::uint32_t schemaVersion{1};
        PlaybackSettings playback{};
        UiSettings ui{};
        PrivacySettings privacy{};
        LibrarySettings library{};

        bool operator==(const SettingsData&) const = default;
    };

    SettingsData settings{};
    std::vector<std::string> fallbackFields{};
    std::vector<std::string> unknownFields{};
    bool migratedFromOldVersion{false};
    bool jsonMalformed{false};
};

class Settings {
  public:
    static constexpr std::uint32_t kCurrentSchemaVersion = 1;

    using Data = SettingsLoadResult::SettingsData;
    using MigrationHook =
        std::function<bool(std::uint32_t fromVersion,
                           const std::map<std::string, std::string, std::less<>>& legacyFlatFields,
                           Data& target, std::vector<std::string>& fallbackFields)>;

    [[nodiscard]] static Data defaults() noexcept {
        return Data{};
    }

    /// Parses settings JSON without throwing. Any invalid, out-of-range,
    /// wrong-type, or missing field falls back safely and is recorded in fallbackFields.
    [[nodiscard]] static SettingsLoadResult
    fromJson(std::string_view json, const MigrationHook& migrationHook = {}) noexcept;

    [[nodiscard]] static std::string toJson(const Data& data);
};

} // namespace aurora::domain::settings
