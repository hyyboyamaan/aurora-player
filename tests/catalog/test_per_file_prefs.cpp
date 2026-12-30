#include "aurora/catalog/PerFilePreferences.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

using namespace aurora::catalog;

} // namespace

TEST_CASE("Slice 169: Per-file playback memory precedence, track heuristics, and privacy",
          "[per_file_prefs]") {
    PlaybackPreferences defaults;
    defaults.speed = 1.0;
    defaults.volumePercent = 80;

    PlaybackPreferences showPrefs;
    showPrefs.speed = 1.25;
    showPrefs.volumePercent = 90;

    PlaybackPreferences filePrefs;
    filePrefs.speed = 1.5;

    const auto resolved = resolveEffectivePreferences(defaults, showPrefs, filePrefs);
    REQUIRE(resolved.speed == 1.5);        // per-file overrides show
    REQUIRE(resolved.volumePercent == 90); // show overrides defaults

    // Track heuristic survives reordered stream IDs
    const std::vector<TrackDescriptor> reordered{
        {10, "en", "Commentary"},
        {22, "ja", "Main Audio"},
        {35, "en", "Main Audio"},
    };
    REQUIRE(matchTrackStreamId(reordered, TrackMatcher{"ja", "Main Audio", 0}) == 22);
    REQUIRE(matchTrackStreamId(reordered, TrackMatcher{"fr", "Missing", 0}) == std::nullopt);

    // History-off writes nothing; clearItem/clearFolder/clearAll work
    PerFilePreferencesStore store;
    store.setHistoryEnabled(false);
    store.savePerFile("id-1", "/shows/a", filePrefs);
    REQUIRE(store.size() == 0);

    store.setHistoryEnabled(true);
    store.savePerFile("id-1", "/shows/a", filePrefs);
    store.savePerFile("id-2", "/shows/b", filePrefs);
    REQUIRE(store.size() == 2);

    store.clearFolder("/shows/a");
    REQUIRE(store.size() == 1);
    REQUIRE_FALSE(store.loadPerFile("id-1").has_value());
    REQUIRE(store.loadPerFile("id-2").has_value());

    store.clearAll();
    REQUIRE(store.size() == 0);
}
