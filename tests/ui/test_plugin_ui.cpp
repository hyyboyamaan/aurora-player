#include "aurora/plugins/PluginManagerModel.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

using namespace aurora::plugins;

PluginManifest makeSampleManifest() {
    PluginManifest m;
    m.id = "org.aurora.now_playing";
    m.name = "Now Playing Badge";
    m.version = SemVer{1, 0, 0};
    m.author = "Aurora";
    m.apiVersion = kSupportedPluginApiVersion;
    m.minAppVersion = SemVer{0, 1, 0};
    m.requestedCapabilities = {"playback.read_state", "ui.now_playing_badge"};
    m.entryPoint = "bin/now_playing.wasm";
    m.contentSha256 = sha256Hex("sample");
    return m;
}

} // namespace

TEST_CASE("Slice 122: Plugin management and consent UI model", "[plugin_ui]") {
    PluginManagerModel model;

    SECTION("plugins are disabled by default and broker fails closed") {
        REQUIRE_FALSE(model.pluginsEnabled());
        REQUIRE(model.broker().denyAllMode());
    }

    SECTION("install consent grants only approved capabilities in plain language") {
        REQUIRE(PluginManagerModel::describeCapabilityPlainLanguage("playback.read_state")
                    .find("playback state") != std::string::npos);

        const auto m = makeSampleManifest();
        // Partial consent: user approves playback.read_state only
        REQUIRE(model.installPlugin(m, {"playback.read_state"}).isOk());
        const auto* entry = model.findPlugin(m.id);
        REQUIRE(entry != nullptr);
        REQUIRE_FALSE(entry->enabled);
        REQUIRE(entry->grantedCapabilities.size() == 1);
        REQUIRE(model.broker().hasCapability(m.id, "playback.read_state"));
        REQUIRE_FALSE(model.broker().hasCapability(m.id, "ui.now_playing_badge"));

        // Enabling while master switch is off fails
        REQUIRE(model.enablePlugin(m.id).isErr());

        // Turn master switch on and enable plugin
        model.setPluginsEnabled(true);
        REQUIRE(model.enablePlugin(m.id).isOk());
        REQUIRE(model.findPlugin(m.id)->enabled);
    }

    SECTION("faulted plugin refuses silent re-enable until fault cleared") {
        const auto m = makeSampleManifest();
        model.setPluginsEnabled(true);
        REQUIRE(model.installPlugin(m, {"playback.read_state"}).isOk());
        REQUIRE(model.enablePlugin(m.id).isOk());

        model.markPluginFaulted(m.id, "Exceeded memory budget");
        const auto* faulted = model.findPlugin(m.id);
        REQUIRE(faulted != nullptr);
        REQUIRE(faulted->faulted);
        REQUIRE_FALSE(faulted->enabled);

        REQUIRE(model.enablePlugin(m.id).isErr());
        REQUIRE(model.clearFaultAndEnable(m.id).isOk());
        REQUIRE_FALSE(model.findPlugin(m.id)->faulted);
    }

    SECTION("attribution, capability revocation, and removal with data deletion") {
        const auto m = makeSampleManifest();
        model.setPluginsEnabled(true);
        REQUIRE(model.installPlugin(m, {"playback.read_state", "ui.now_playing_badge"}).isOk());
        model.setPluginData(m.id, "last_track", "Sample");

        REQUIRE(model.formatAttributionLabel(m.id, "Playing") ==
                "Plugin: Now Playing Badge | Playing");

        REQUIRE(model.revokeCapability(m.id, "ui.now_playing_badge").isOk());
        REQUIRE_FALSE(model.broker().hasCapability(m.id, "ui.now_playing_badge"));

        REQUIRE(model.removePlugin(m.id).isOk());
        REQUIRE(model.findPlugin(m.id) == nullptr);
        REQUIRE_FALSE(model.broker().hasCapability(m.id, "playback.read_state"));
    }
}
