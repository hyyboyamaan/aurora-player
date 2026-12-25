#include "aurora/platform/LinuxPortalAdapter.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace aurora::platform;

TEST_CASE("Slice 078: LinuxPortalPathPolicy detects document portal paths and sidecar limits",
          "[linux_portals]") {
    REQUIRE(LinuxPortalPathPolicy::isDocumentPortalPath("/run/user/1000/doc/a1b2c3/movie.mkv"));
    REQUIRE(!LinuxPortalPathPolicy::canAutoDiscoverSidecars("/run/user/1000/doc/a1b2c3/movie.mkv"));
    REQUIRE(!LinuxPortalPathPolicy::isDocumentPortalPath("/home/user/Videos/movie.mkv"));
    REQUIRE(LinuxPortalPathPolicy::canAutoDiscoverSidecars("/home/user/Videos/movie.mkv"));
    REQUIRE(!LinuxPortalPathPolicy::portalLimitationMessage().empty());

    LinuxPortalInhibitor inh;
    REQUIRE(!inh.isInhibited());
    inh.setPlayingVideo(true);
    REQUIRE(inh.isInhibited());
    inh.setPlayingVideo(false);
    REQUIRE(!inh.isInhibited());
}
