#include "aurora/app/playback/RemoteInputMapper.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <sstream>

using namespace aurora::app::playback;

TEST_CASE("Slice 116: RemoteInputMapper defaults, repeats, debouncing, conflicts, and INPUT.md",
          "[app][input_mapping]") {
    ActionRegistry registry;
    RemoteInputMapper mapper;

    // Default mappings + debouncing + repeats.
    REQUIRE(mapper.resolve(InputDeviceKind::MediaKey, "MediaPlayPause", InputEventPhase::Press,
                           1000) == "playback.play_pause");
    // Repeat on non-repeatable play_pause is ignored.
    REQUIRE_FALSE(
        mapper.resolve(InputDeviceKind::MediaKey, "MediaPlayPause", InputEventPhase::Repeat, 1100)
            .has_value());
    // Repeat on seek is allowed after debounce window.
    REQUIRE(mapper.resolve(InputDeviceKind::Gamepad, "GamepadR1", InputEventPhase::Press, 1000) ==
            "playback.seek_forward");
    REQUIRE_FALSE(
        mapper.resolve(InputDeviceKind::Gamepad, "GamepadR1", InputEventPhase::Repeat, 1020)
            .has_value());
    REQUIRE(mapper.resolve(InputDeviceKind::Gamepad, "GamepadR1", InputEventPhase::Repeat, 1100) ==
            "playback.seek_forward");

    // Conflict with keyboard shortcut ("Space") rejected.
    REQUIRE(mapper.setBinding(InputDeviceKind::IrRemote, "Space", "audio.mute", registry).isErr());

    // Profile switching & persistence.
    mapper.setActiveProfile("couch");
    REQUIRE(mapper.setBinding(InputDeviceKind::Gamepad, "GamepadY", "view.fullscreen", registry)
                .isOk());
    REQUIRE(mapper.resolve(InputDeviceKind::Gamepad, "GamepadY", InputEventPhase::Press, 2000) ==
            "view.fullscreen");

    const std::string saved = mapper.serializeProfileOverridesJson();
    RemoteInputMapper restored;
    restored.loadProfileOverridesJson(saved);
    restored.setActiveProfile("couch");
    REQUIRE(restored.resolve(InputDeviceKind::Gamepad, "GamepadY", InputEventPhase::Press, 2000) ==
            "view.fullscreen");

    // Session diagnostics recorded.
    REQUIRE_FALSE(mapper.sessionDiagnostics().empty());

    // Verify docs/user/INPUT.md matches generated output.
    const auto docPath = std::filesystem::path(__FILE__).parent_path().parent_path().parent_path() /
                         "docs" / "user" / "INPUT.md";
    std::ifstream ifs(docPath, std::ios::binary);
    REQUIRE(ifs.is_open());
    std::ostringstream buf;
    buf << ifs.rdbuf();
    std::string actual = buf.str();
    actual.erase(std::remove(actual.begin(), actual.end(), '\r'), actual.end());
    REQUIRE(actual == mapper.generateInputMarkdown());
}
