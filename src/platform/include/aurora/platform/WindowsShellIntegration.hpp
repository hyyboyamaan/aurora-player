#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::platform {

struct WinRegistryEntry {
    std::string keyPath;
    std::string valueName;
    std::string valueData;
};

struct MediaMetadataSummary {
    std::string title;
    std::string artist;
    std::int64_t durationMs{0};
    bool isPlaying{false};
};

class ISystemMediaControls {
  public:
    virtual ~ISystemMediaControls() = default;
    virtual void updateMetadata(const MediaMetadataSummary& meta) = 0;
    virtual void clear() = 0;
};

class NullSystemMediaControls final : public ISystemMediaControls {
  public:
    void updateMetadata(const MediaMetadataSummary&) override {}
    void clear() override {}
};

class WinPathNormalizer {
  public:
    static constexpr std::size_t kLegacyMaxPath = 260;

    [[nodiscard]] static std::string normalize(std::string_view input);
    [[nodiscard]] static bool isUncPath(std::string_view input) noexcept;
    [[nodiscard]] static bool isExtendedLengthPath(std::string_view input) noexcept;
};

class WindowsAssociationBuilder {
  public:
    static constexpr std::string_view kProgId = "AuroraPlayer.Media.1";
    static constexpr std::string_view kDefaultAppsSettingsUri = "ms-settings:defaultapps";

    [[nodiscard]] static std::vector<WinRegistryEntry>
    buildOpenWithEntries(std::string_view exePath, const std::vector<std::string>& extensions);

    [[nodiscard]] static std::vector<std::string>
    buildUninstallKeyPaths(const std::vector<std::string>& extensions);
};

class WindowsJumpListPolicy {
  public:
    [[nodiscard]] static std::vector<std::string>
    filterRecentForJumpList(const std::vector<std::string>& recentItems, bool historyEnabled);
};

class WindowsSleepInhibitor {
  public:
    ~WindowsSleepInhibitor();

    void setPlayingVideo(bool playingVideo) noexcept;
    [[nodiscard]] bool isInhibited() const noexcept {
        return active_;
    }

  private:
    bool active_{false};
};

} // namespace aurora::platform
