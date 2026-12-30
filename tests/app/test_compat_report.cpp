#include "aurora/app/CompatReportBuilder.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

using namespace aurora::app;

} // namespace

TEST_CASE("Slice 158: Privacy-respecting compatibility report redaction and preview",
          "[compat_report]") {
    CompatReportInput input;
    input.osVersion = "Windows 11 24H2";
    input.gpuDriver = "RTX 4060 560.xx";
    input.audioDevice = "Alice's Secret Studio DAC";
    input.appVersion = "0.2.0";
    input.codec = "AV1";
    input.container = "MKV";
    input.hwdecState = "d3d11va";
    input.mediaTitle = "Confidential Family Video";
    input.filePathOrUrl = R"(C:\Users\Alice\Private\clip.mkv)";
    input.notes = "Stutter when seeking https://user:pw@private.nas/video.mkv";
    input.recentLogs = {R"(cplayer: Failed opening C:\Users\Alice\Private\clip.mkv)"};

    const auto bundle = CompatReportBuilder::build(input);
    REQUIRE(bundle.privacyNotice.find("Nothing is sent automatically") != std::string::npos);
    REQUIRE(bundle.previewDiff.size() == 3);

    REQUIRE(bundle.reportBody.find("Alice") == std::string::npos);
    REQUIRE(bundle.reportBody.find("Confidential Family Video") == std::string::npos);
    REQUIRE(bundle.reportBody.find("private.nas") == std::string::npos);
    REQUIRE(bundle.reportBody.find("RTX 4060") != std::string::npos);
    REQUIRE(bundle.reportBody.find("AV1 / MKV") != std::string::npos);
}
