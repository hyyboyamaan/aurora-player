#include "aurora/platform/WindowsShellIntegration.hpp"

#include <algorithm>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace aurora::platform {

bool WinPathNormalizer::isExtendedLengthPath(std::string_view input) noexcept {
    return input.starts_with(R"(\\?\)") || input.starts_with("//?/");
}

bool WinPathNormalizer::isUncPath(std::string_view input) noexcept {
    if (isExtendedLengthPath(input)) {
        return input.starts_with(R"(\\?\UNC\)") || input.starts_with("//?/UNC/");
    }
    return input.starts_with(R"(\\)") || input.starts_with("//");
}

std::string WinPathNormalizer::normalize(std::string_view input) {
    if (input.empty()) {
        return {};
    }
    std::string s(input);
    std::replace(s.begin(), s.end(), '/', '\\');

    if (isExtendedLengthPath(s)) {
        return s;
    }
    if (s.starts_with(R"(\\)")) {
        // UNC path: \\server\share\... -> \\?\UNC\server\share\... when long or explicit
        if (s.size() >= kLegacyMaxPath - 12) {
            return std::string(R"(\\?\UNC\)") + s.substr(2);
        }
        return s;
    }
    if (s.size() >= 3 && s[1] == ':' && s[2] == '\\' && s.size() >= kLegacyMaxPath - 12) {
        return std::string(R"(\\?\)") + s;
    }
    return s;
}

std::vector<WinRegistryEntry>
WindowsAssociationBuilder::buildOpenWithEntries(std::string_view exePath,
                                                const std::vector<std::string>& extensions) {
    std::vector<WinRegistryEntry> entries;
    const std::string quotedExe = "\"" + std::string(exePath) + "\" \"%1\"";
    entries.push_back(WinRegistryEntry{
        .keyPath = R"(HKCU\Software\Classes\AuroraPlayer.Media.1)",
        .valueName = "",
        .valueData = "Aurora Player Media File",
    });
    entries.push_back(WinRegistryEntry{
        .keyPath = R"(HKCU\Software\Classes\AuroraPlayer.Media.1\shell\open\command)",
        .valueName = "",
        .valueData = quotedExe,
    });
    for (const auto& ext : extensions) {
        if (ext.empty() || ext.front() != '.') {
            continue;
        }
        entries.push_back(WinRegistryEntry{
            .keyPath = R"(HKCU\Software\Classes\)" + ext + R"(\OpenWithProgids)",
            .valueName = std::string(kProgId),
            .valueData = "",
        });
    }
    return entries;
}

std::vector<std::string>
WindowsAssociationBuilder::buildUninstallKeyPaths(const std::vector<std::string>& extensions) {
    std::vector<std::string> keys;
    keys.emplace_back(R"(HKCU\Software\Classes\AuroraPlayer.Media.1)");
    for (const auto& ext : extensions) {
        if (!ext.empty() && ext.front() == '.') {
            keys.push_back(R"(HKCU\Software\Classes\)" + ext +
                           R"(\OpenWithProgids\AuroraPlayer.Media.1)");
        }
    }
    return keys;
}

std::vector<std::string>
WindowsJumpListPolicy::filterRecentForJumpList(const std::vector<std::string>& recentItems,
                                               bool historyEnabled) {
    if (!historyEnabled) {
        return {};
    }
    return recentItems;
}

WindowsSleepInhibitor::~WindowsSleepInhibitor() {
    setPlayingVideo(false);
}

void WindowsSleepInhibitor::setPlayingVideo(bool playingVideo) noexcept {
    if (active_ == playingVideo) {
        return;
    }
    active_ = playingVideo;
#ifdef _WIN32
    if (active_) {
        (void)SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED);
    } else {
        (void)SetThreadExecutionState(ES_CONTINUOUS);
    }
#endif
}

} // namespace aurora::platform
