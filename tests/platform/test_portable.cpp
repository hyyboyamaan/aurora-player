#include "aurora/platform/PortableMode.hpp"

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>

namespace {

using namespace aurora::platform;

} // namespace

TEST_CASE("Slice 172: Portable mode isolates data and blocks system writes", "[portable]") {
    const auto baseDir = std::filesystem::temp_directory_path() / "aurora_slice172_portable";
    const auto exeDir = baseDir / "usb_aurora";
    const auto profileDir = baseDir / "user_profile";
    std::error_code ec;
    std::filesystem::remove_all(baseDir, ec);
    std::filesystem::create_directories(exeDir, ec);

    // Installed mode by default
    auto installed = PortableModeResolver::resolvePaths(exeDir, profileDir, false);
    REQUIRE(installed.isOk());
    REQUIRE_FALSE(installed.value().isPortable);
    REQUIRE(installed.value().dataRoot == profileDir);
    REQUIRE(PortableModeResolver::allowsSystemRegistrations(false));

    // CLI --portable flag isolates everything under exeDir/data and forbids registry/associations
    auto cliPortable = PortableModeResolver::resolvePaths(exeDir, profileDir, true);
    REQUIRE(cliPortable.isOk());
    REQUIRE(cliPortable.value().isPortable);
    REQUIRE(cliPortable.value().dataRoot == exeDir / "data");
    REQUIRE(cliPortable.value().databaseFile == exeDir / "data" / "aurora.db");
    REQUIRE_FALSE(PortableModeResolver::allowsSystemRegistrations(true));

    // Marker file also activates portable mode
    {
        std::ofstream marker(exeDir / "portable.marker");
        marker << "1";
    }
    auto markerPortable = PortableModeResolver::resolvePaths(exeDir, profileDir, false);
    REQUIRE(markerPortable.isOk());
    REQUIRE(markerPortable.value().isPortable);

    // Read-only portable media fails explicitly without falling back to profileDir
    auto readOnlyErr = PortableModeResolver::resolvePaths(exeDir, profileDir, true, false);
    REQUIRE(readOnlyErr.isErr());

    // Removable drive letter change resolves via rootId + relative path
    const auto resolved = PortableModeResolver::resolveRemovableMedia("F:/", "Movies/demo.mkv");
    REQUIRE(resolved.generic_string() == "F:/Movies/demo.mkv");

    std::filesystem::remove_all(baseDir, ec);
}
