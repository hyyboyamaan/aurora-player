#include "aurora/domain/playback/DecodePathInfo.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace aurora::domain::playback;

TEST_CASE("Slice 103: HwdecDiagnostics derives DecodePathInfo from engine probe only",
          "[playback][hwdec_info]") {
    REQUIRE(HwdecDiagnostics::mpvHwdecOption(HwdecPolicy::AutoSafe) == "auto-safe");
    REQUIRE(HwdecDiagnostics::mpvHwdecOption(HwdecPolicy::PreferHardware) == "auto");
    REQUIRE(HwdecDiagnostics::mpvHwdecOption(HwdecPolicy::SoftwareOnly) == "no");

    const auto hw =
        HwdecDiagnostics::fromEngineProbe("d3d11va", "hevc", 3840, 2160, {"d3d11va", "dxva2"}, "");
    REQUIRE(hw.isHardware);
    REQUIRE(hw.activeApi == "d3d11va");
    REQUIRE(HwdecDiagnostics::formatRedactedSummary(hw) == "HW [d3d11va] hevc 3840x2160");

    const auto sw = HwdecDiagnostics::fromEngineProbe("no", "av1", 1920, 1080, {"d3d11va"},
                                                      "codec unsupported by hwdec");
    REQUIRE_FALSE(sw.isHardware);
    REQUIRE(sw.activeApi == "software");
    REQUIRE(sw.fallbackReason == "codec unsupported by hwdec");
    REQUIRE(HwdecDiagnostics::formatRedactedSummary(sw).find("SW [software]") == 0);
}
