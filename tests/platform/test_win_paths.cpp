#include "aurora/platform/WindowsShellIntegration.hpp"

#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

using namespace aurora::platform;

TEST_CASE("Slice 074: WinPathNormalizer handles long, UNC, and non-ASCII paths", "[win_paths]") {
    const std::string longPath =
        "C:/Users/Aurora/" + std::string(280, 'a') + "/\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.mkv";
    const auto normLong = WinPathNormalizer::normalize(longPath);
    REQUIRE(WinPathNormalizer::isExtendedLengthPath(normLong));
    REQUIRE(normLong.find("\\\\?\\C:\\Users\\Aurora\\") == 0);

    const std::string shortUnc = R"(\\fileserver\media\clip.mp4)";
    REQUIRE(WinPathNormalizer::isUncPath(shortUnc));
    REQUIRE(WinPathNormalizer::normalize(shortUnc) == shortUnc);

    const std::string longUnc = R"(\\fileserver\media\)" + std::string(270, 'b') + R"(\film.mp4)";
    const auto normUnc = WinPathNormalizer::normalize(longUnc);
    REQUIRE(WinPathNormalizer::isUncPath(normUnc));
    REQUIRE(normUnc.starts_with(R"(\\?\UNC\fileserver\media\)"));
}

TEST_CASE("Slice 074: Windows Open-With ProgID, jump-list history, and sleep inhibitor",
          "[win_paths]") {
    const std::vector<std::string> exts{".mp4", ".mkv", ".flac"};
    const auto entries = WindowsAssociationBuilder::buildOpenWithEntries(
        R"(C:\Users\Test\AppData\Local\Programs\Aurora Player\aurora_desktop.exe)", exts);
    REQUIRE(entries.size() == 5);
    REQUIRE(entries[0].keyPath.starts_with(R"(HKCU\Software\Classes\)"));
    REQUIRE(WindowsAssociationBuilder::kDefaultAppsSettingsUri == "ms-settings:defaultapps");

    const auto uninstallKeys = WindowsAssociationBuilder::buildUninstallKeyPaths(exts);
    REQUIRE(uninstallKeys.size() == 4);

    const std::vector<std::string> recents{"movie1.mp4", "movie2.mkv"};
    REQUIRE(WindowsJumpListPolicy::filterRecentForJumpList(recents, true).size() == 2);
    REQUIRE(WindowsJumpListPolicy::filterRecentForJumpList(recents, false).empty());

    WindowsSleepInhibitor inhibitor;
    REQUIRE(!inhibitor.isInhibited());
    inhibitor.setPlayingVideo(true);
    REQUIRE(inhibitor.isInhibited());
    inhibitor.setPlayingVideo(false);
    REQUIRE(!inhibitor.isInhibited());
}
