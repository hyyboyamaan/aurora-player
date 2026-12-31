cmake_minimum_required(VERSION 3.24)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" AURORA_VERSION_RAW)
string(STRIP "${AURORA_VERSION_RAW}" AURORA_VERSION)

project(AuroraPlayer
    VERSION "${AURORA_VERSION}"
    DESCRIPTION "Aurora Player (provisional codename) - Offline-first media player"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Single source of truth for provisional reverse-domain app ID and display name (see docs/IDENTITY.md)
set(AURORA_APP_ID "org.example.aurora" CACHE STRING "Reverse-domain application ID (provisional)")
set(AURORA_DISPLAY_NAME "Aurora Player (Provisional)" CACHE STRING "Application display name (provisional)")

option(AURORA_BUILD_UI "Build Qt 6 / QML UI" OFF)
option(AURORA_BUILD_MPV "Build libmpv playback adapter" OFF)
option(AURORA_AUTO_ENABLE_BACKENDS "Auto-enable UI and libmpv when found" OFF)
option(AURORA_BUILD_TESTS "Build unit tests" ON)
option(AURORA_ENABLE_ANDROID "Enable Android build configuration" OFF)
option(AURORA_ENABLE_RUST "Enable optional isolated Rust services" OFF)
option(AURORA_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(AURORA_ENABLE_DEV_GALLERY "Include dev-only QML component gallery screen" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerWarnings)

include(FetchContent)
FetchContent_Declare(
    aurora_sqlite3_amalgamation
    URL https://www.sqlite.org/2026/sqlite-amalgamation-3550000.zip
    URL_HASH SHA256=c3408626159420e3096ff78825648787eb92e3e1250ecbae1ea096cfeb1fd782
)
FetchContent_MakeAvailable(aurora_sqlite3_amalgamation)

add_library(aurora_sqlite3 STATIC
    "${aurora_sqlite3_amalgamation_SOURCE_DIR}/sqlite3.c"
)
target_include_directories(aurora_sqlite3
    PUBLIC
        "${aurora_sqlite3_amalgamation_SOURCE_DIR}"
)
target_compile_definitions(aurora_sqlite3
    PRIVATE
        SQLITE_ENABLE_FTS5=1
        SQLITE_THREADSAFE=1
        SQLITE_DQS=0
)
if(UNIX AND NOT APPLE)
    target_link_libraries(aurora_sqlite3 PRIVATE dl pthread)
endif()

add_library(aurora_persistence STATIC
    src/persistence/MigrationRunner.cpp
    src/persistence/SqliteDatabase.cpp
)
target_include_directories(aurora_persistence
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/persistence/include"
)
target_link_libraries(aurora_persistence
    PUBLIC
        aurora_core
    PRIVATE
        aurora_sqlite3
)
aurora_set_compiler_warnings(aurora_persistence)

add_library(aurora_catalog STATIC
    src/catalog/CatalogScanner.cpp
    src/catalog/CatalogSchema.cpp
    src/catalog/IncrementalRescanner.cpp
    src/catalog/LibraryRoots.cpp
    src/catalog/MetadataExtractor.cpp
    src/catalog/SqliteCatalogRepositories.cpp
    src/catalog/ThumbnailCache.cpp
    src/catalog/WatchHistoryService.cpp
    src/catalog/CatalogSearch.cpp
    src/catalog/SqlitePlaylistStore.cpp
    src/catalog/DataPortability.cpp
    src/catalog/BookmarkService.cpp
    src/catalog/NetworkLocations.cpp
    src/catalog/UpnpDiscovery.cpp
    src/catalog/PreviewThumbnailProvider.cpp
    src/catalog/PerFilePreferences.cpp
    src/catalog/CollectionsAndTags.cpp
    src/catalog/ShowsAndAutoplay.cpp
)
target_include_directories(aurora_catalog
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/catalog/include"
)
target_link_libraries(aurora_catalog
    PUBLIC
        aurora_core
        aurora_persistence
)
aurora_set_compiler_warnings(aurora_catalog)

add_library(aurora_plugins STATIC
    src/plugins/PluginManifest.cpp
    src/plugins/PluginHost.cpp
    src/plugins/CapabilityBroker.cpp
    src/plugins/PluginManagerModel.cpp
)
target_include_directories(aurora_plugins
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/plugins/include"
)
target_link_libraries(aurora_plugins
    PUBLIC
        aurora_core
)
aurora_set_compiler_warnings(aurora_plugins)

add_library(aurora_core STATIC
    src/domain/BuildInfo.cpp
    src/domain/errors/Error.cpp
    src/domain/errors/Redaction.cpp
    src/domain/security/InputValidators.cpp
    src/domain/perf/MemoryBudgets.cpp
    src/domain/logging/LogSinks.cpp
    src/domain/media/MediaItem.cpp
    src/domain/media/MediaLocator.cpp
    src/domain/media/MediaMetadata.cpp
    src/domain/playback/PlaybackPosition.cpp
    src/domain/playback/PlaybackStateMachine.cpp
    src/domain/playback/AudioOutputConfig.cpp
    src/domain/playback/TrackInfo.cpp
    src/domain/playback/ChapterInfo.cpp
    src/domain/playback/AbLoopModel.cpp
    src/domain/playback/EqualizerModel.cpp
    src/domain/playback/VideoAdjustModel.cpp
    src/domain/playback/AudioVisualizer.cpp
    src/domain/playback/ColorPipeline.cpp
    src/domain/playback/DecodePathInfo.cpp
    src/domain/playback/HwdecFallbackPolicy.cpp
    src/domain/playback/ReplayGainModel.cpp
    src/domain/playback/SubtitleStyle.cpp
    src/domain/playback/StatsOverlayModel.cpp
    src/domain/playback/NetworkStream.cpp
    src/domain/playback/StreamingProtocolPolicy.cpp
    src/domain/playback/TvFocusModel.cpp
    src/domain/playback/VideoGeometry.cpp
    src/domain/playback/RenderQualityProfile.cpp
    src/domain/playlist/Playlist.cpp
    src/domain/playlist/PlaylistSerializer.cpp
    src/domain/queue/PlaybackQueue.cpp
    src/domain/settings/Settings.cpp
)
target_include_directories(aurora_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/domain/include"
)
target_compile_definitions(aurora_core
    PRIVATE
        AURORA_VERSION_STRING="${AURORA_VERSION}"
)
target_compile_features(aurora_core PUBLIC cxx_std_20)
aurora_set_compiler_warnings(aurora_core)

add_library(aurora_playback_interface INTERFACE)
target_include_directories(aurora_playback_interface
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/playback/interface/include"
)
target_link_libraries(aurora_playback_interface INTERFACE aurora_core)

add_library(aurora_app_interface INTERFACE)
target_include_directories(aurora_app_interface
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/app/include"
)
target_link_libraries(aurora_app_interface INTERFACE aurora_core)

add_library(aurora_app_core STATIC
    src/app/CliParser.cpp
    src/app/SingleInstanceGuard.cpp
    src/app/AppActivityPolicy.cpp
    src/app/LocalizationManager.cpp
    src/app/OnboardingModel.cpp
    src/app/UpdateMetadataVerifier.cpp
    src/app/CompatReportBuilder.cpp
    src/app/WindowModeModel.cpp
    src/app/UserThemeLoader.cpp
    src/app/SleepTimer.cpp
    src/app/SeekPreviewModel.cpp
    src/app/playback/AudioOnlyController.cpp
    src/app/playback/FrameExporter.cpp
    src/app/playback/StreamQualitySelector.cpp
    src/app/composition/AppComposition.cpp
    src/app/concurrency/ManualDispatcher.cpp
    src/app/playback/ActionRegistry.cpp
    src/app/playback/SubtitleProviderService.cpp
    src/app/playback/RemoteInputMapper.cpp
    src/app/playback/AudioControlsModel.cpp
    src/app/playback/AudioDeviceManager.cpp
    src/app/playback/DropProcessor.cpp
    src/app/playback/EngineSupervisor.cpp
    src/app/playback/MediaFileFilters.cpp
    src/app/playback/M3uPlaylistCodec.cpp
    src/app/playback/PlaybackService.cpp
    src/app/playback/ResumePolicy.cpp
    src/app/playback/SeekBarModel.cpp
    src/app/playback/SubtitleLoader.cpp
    src/app/storage/JsonSettingsStore.cpp
    src/app/storage/RecentMediaStore.cpp
    src/app/storage/StdFileSystem.cpp
)
target_include_directories(aurora_app_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src/app/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/app/composition/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/app/playback/include"
)
target_link_libraries(aurora_app_core
    PUBLIC
        aurora_app_interface
        aurora_playback_interface
        aurora_core
)
aurora_set_compiler_warnings(aurora_app_core)

add_executable(aurora_player
    src/app/main.cpp
)
target_link_libraries(aurora_player
    PRIVATE
        aurora_core
        aurora_playback_interface
)
aurora_set_compiler_warnings(aurora_player)

if(AURORA_AUTO_ENABLE_BACKENDS)
    if(NOT AURORA_BUILD_UI)
        find_package(Qt6 6.5 QUIET COMPONENTS Core Gui Network Qml Quick QuickControls2 OpenGL)
        if(Qt6_FOUND)
            set(AURORA_BUILD_UI ON)
        endif()
    endif()
    if(NOT AURORA_BUILD_MPV)
        find_package(AuroraMpv QUIET)
        if(AuroraMpv_FOUND)
            set(AURORA_BUILD_MPV ON)
        endif()
    endif()
endif()

message(STATUS "Aurora suites enabled: core=ON tests=${AURORA_BUILD_TESTS} ui=${AURORA_BUILD_UI} mpv=${AURORA_BUILD_MPV}")

if(AURORA_BUILD_TESTS)
    enable_testing()
    find_package(Catch2 3 CONFIG QUIET)
    if(NOT Catch2_FOUND)
        include(FetchContent)
        FetchContent_Declare(
            Catch2
            GIT_REPOSITORY https://github.com/catchorg/Catch2.git
            GIT_TAG v3.7.1
        )
        FetchContent_MakeAvailable(Catch2)
    endif()
endif()

if(AURORA_BUILD_UI)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 OpenGL)
    qt_standard_project_setup()
    if(AURORA_ENABLE_ANDROID AND ANDROID)
        add_subdirectory(apps/android)
    else()
        add_subdirectory(apps/desktop)
    endif()
endif()

if(AURORA_BUILD_MPV)
    find_package(AuroraMpv REQUIRED)
    add_subdirectory(src/playback/mpv)
endif()

if(AURORA_BUILD_TESTS)

    add_executable(aurora_core_tests
        src/playback/mpv/MpvEventMapper.cpp
        src/playback/mpv/MpvEventPump.cpp
        src/playback/mpv/MpvPropertyTable.cpp
        tests/domain/test_build_info.cpp
        tests/domain/test_errors.cpp
        tests/domain/test_logger.cpp
        tests/domain/test_logging_redaction.cpp
        tests/domain/test_input_validation.cpp
        tests/domain/test_memory_budget.cpp
        tests/fuzz/fuzz_targets.cpp
        tests/reliability/test_soak_runner.cpp
        tests/domain/test_media_item.cpp
        tests/domain/test_playback_models.cpp
        tests/domain/test_playlist.cpp
        tests/domain/test_queue.cpp
        tests/domain/test_settings_model.cpp
        tests/domain/test_state_machine.cpp
        tests/playback/support/MockEngine.cpp
        tests/playback/test_engine_contract.cpp
        tests/playback/test_engine_interface.cpp
        tests/playback/test_chapters.cpp
        tests/playback/test_abloop.cpp
        tests/playback/test_audio_output.cpp
        tests/playback/test_equalizer.cpp
        tests/playback/test_video_adjust.cpp
        tests/playback/test_visualization.cpp
        tests/playback/test_hdr_color.cpp
        tests/playback/test_hwdec_info.cpp
        tests/playback/test_hwdec_fallback.cpp
        tests/playback/test_replaygain.cpp
        tests/playback/test_sub_style.cpp
        tests/ui/test_stats_overlay.cpp
        tests/playback/test_network_stream.cpp
        tests/playback/test_protocols.cpp
        tests/ui/test_tv_focus.cpp
        tests/playback/test_header_leak.cpp
        tests/playback/test_mpv_events.cpp
        tests/playback/test_mpv_mapper.cpp
        tests/playback/test_mpv_props.cpp
        tests/app/test_app_interfaces.cpp
        tests/app/test_audio_controls.cpp
        tests/app/test_composition.cpp
        tests/app/test_delays.cpp
        tests/app/test_dispatch.cpp
        tests/app/test_ext_subs.cpp
        tests/app/test_m3u.cpp
        tests/app/test_playback_transport.cpp
        tests/app/test_queue_playback.cpp
        tests/app/test_recents.cpp
        tests/app/test_seek.cpp
        tests/app/test_settings_store.cpp
        tests/app/test_tracks.cpp
        tests/app/test_subtitle_provider.cpp
        tests/app/test_input_mapping.cpp
        tests/app/test_fault_injection.cpp
        tests/app/test_activity_policy.cpp
        tests/app/test_i18n.cpp
        tests/app/test_locale.cpp
        tests/app/test_update_metadata.cpp
        tests/app/test_compat_report.cpp
        tests/app/test_sleep_timer.cpp
        src/platform/AndroidAudioFocus.cpp
        src/platform/AndroidIntentSanitizer.cpp
        src/platform/AndroidLifecycle.cpp
        src/platform/AndroidMediaSession.cpp
        src/platform/AndroidPipController.cpp
        src/platform/AndroidSaf.cpp
        src/platform/AndroidSurfaceController.cpp
        src/platform/DesktopMediaSession.cpp
        src/platform/LinuxPortalAdapter.cpp
        src/platform/MacosBookmarks.cpp
        src/platform/PowerInhibitor.cpp
        src/platform/WindowsShellIntegration.cpp
        src/platform/PortableMode.cpp
        src/platform/AuroraUriHandler.cpp
        src/platform/CredentialStore.cpp
        tests/platform/test_android_intents.cpp
        tests/platform/test_android_platform.cpp
        tests/platform/test_linux_portals.cpp
        tests/platform/test_macos_bookmarks.cpp
        tests/platform/test_media_session_desktop.cpp
        tests/platform/test_power_inhibit.cpp
        tests/platform/test_win_paths.cpp
        tests/platform/test_portable.cpp
        tests/platform/test_uri_scheme.cpp
        tests/platform/test_credentials.cpp
        tests/app/test_cli.cpp
        tests/app/test_single_instance.cpp
        tests/app/test_audio_devices.cpp
        tests/persistence/test_sqlite.cpp
        tests/catalog/test_catalog_repo.cpp
        tests/catalog/test_metadata.cpp
        tests/catalog/test_library_roots.cpp
        tests/catalog/test_scanner.cpp
        tests/catalog/test_rescan.cpp
        tests/catalog/test_thumbnails.cpp
        tests/catalog/test_watch_history.cpp
        tests/catalog/test_library_search.cpp
        tests/catalog/test_playlist_store.cpp
        tests/catalog/test_data_portability.cpp
        tests/catalog/test_bookmarks.cpp
        tests/catalog/test_net_locations.cpp
        tests/catalog/test_upnp.cpp
        tests/catalog/test_preview_thumbs.cpp
        tests/catalog/test_per_file_prefs.cpp
        tests/catalog/test_tags.cpp
        tests/catalog/test_shows.cpp
        tests/plugins/test_plugin_manifest.cpp
        tests/plugins/test_plugin_host.cpp
        tests/plugins/test_plugin_broker.cpp
        tests/ui/test_plugin_ui.cpp
        tests/ui/test_onboarding.cpp
        tests/ui/test_window_modes.cpp
        tests/ui/test_user_themes.cpp
        tests/ui/test_seek_preview.cpp
        src/ui/bridge/include/aurora/ui/bridge/SeekPreviewBridge.hpp
        src/ui/bridge/SeekPreviewBridge.cpp
        tests/playback/test_audio_only.cpp
        tests/playback/test_geometry.cpp
        tests/playback/test_render_profiles.cpp
        tests/playback/test_frame_export.cpp
        tests/playback/test_stream_quality.cpp
    )
    target_include_directories(aurora_core_tests
        PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/include"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/playback/mpv"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/bridge/include"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/playback"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/app"
    )
    target_link_libraries(aurora_core_tests
        PRIVATE
            aurora_core
            aurora_playback_interface
            aurora_app_interface
            aurora_app_core
            aurora_persistence
            aurora_catalog
            aurora_plugins
            $<$<TARGET_EXISTS:Qt6::Network>:Qt6::Network>
            $<$<TARGET_EXISTS:Qt6::Gui>:Qt6::Gui>
            $<$<TARGET_EXISTS:Qt6::Quick>:Qt6::Quick>
            Catch2::Catch2WithMain
    )
    aurora_set_compiler_warnings(aurora_core_tests)

    include(CTest)
    add_test(NAME domain.build_info COMMAND aurora_core_tests "[domain]")
    add_test(NAME domain.errors COMMAND aurora_core_tests "[errors]")
    add_test(NAME domain.logger COMMAND aurora_core_tests "[logger]")
    add_test(NAME domain.logging_redaction COMMAND aurora_core_tests "[logging_redaction]")
    add_test(NAME domain.input_validation COMMAND aurora_core_tests "[input_validation]")
    add_test(NAME domain.memory_budget COMMAND aurora_core_tests "[memory_budget]")
    add_test(NAME security.fuzz_smoke COMMAND aurora_core_tests "[fuzz_smoke]")
    add_test(NAME reliability.soak_smoke COMMAND aurora_core_tests "[soak_smoke]")
    add_test(NAME domain.media_item COMMAND aurora_core_tests "[media_item]")
    add_test(NAME domain.playback_models COMMAND aurora_core_tests "[playback_models]")
    add_test(NAME domain.playlist COMMAND aurora_core_tests "[playlist]")
    add_test(NAME domain.queue COMMAND aurora_core_tests "[queue]")
    add_test(NAME domain.settings_model COMMAND aurora_core_tests "[settings_model]")
    add_test(NAME domain.state_machine COMMAND aurora_core_tests "[state_machine]")
    add_test(NAME playback.interface COMMAND aurora_core_tests "[interface]")
    add_test(NAME playback.chapters COMMAND aurora_core_tests "[chapters]")
    add_test(NAME playback.abloop COMMAND aurora_core_tests "[abloop]")
    add_test(NAME playback.audio_output COMMAND aurora_core_tests "[audio_output]")
    add_test(NAME playback.equalizer COMMAND aurora_core_tests "[equalizer]")
    add_test(NAME playback.video_adjust COMMAND aurora_core_tests "[video_adjust]")
    add_test(NAME playback.visualization COMMAND aurora_core_tests "[visualization]")
    add_test(NAME playback.hdr_color COMMAND aurora_core_tests "[hdr_color]")
    add_test(NAME playback.hwdec_info COMMAND aurora_core_tests "[hwdec_info]")
    add_test(NAME playback.hwdec_fallback COMMAND aurora_core_tests "[hwdec_fallback]")
    add_test(NAME playback.replaygain COMMAND aurora_core_tests "[replaygain]")
    add_test(NAME playback.sub_style COMMAND aurora_core_tests "[sub_style]")
    add_test(NAME ui.stats_overlay COMMAND aurora_core_tests "[stats_overlay]")
    add_test(NAME playback.network_stream COMMAND aurora_core_tests "[network_stream]")
    add_test(NAME playback.protocols COMMAND aurora_core_tests "[protocols]")
    add_test(NAME ui.tv_focus COMMAND aurora_core_tests "[tv_focus]")
    add_test(NAME playback.engine_contract COMMAND aurora_core_tests "[engine_contract]")
    add_test(NAME playback.mpv_events COMMAND aurora_core_tests "[mpv_events]")
    add_test(NAME playback.mpv_mapper COMMAND aurora_core_tests "[mpv_mapper]")
    add_test(NAME playback.mpv_props COMMAND aurora_core_tests "[mpv_props]")
    add_test(NAME app.interfaces COMMAND aurora_core_tests "[app_interfaces]")
    add_test(NAME app.cli COMMAND aurora_core_tests "[cli]")
    add_test(NAME app.single_instance COMMAND aurora_core_tests "[single_instance]")
    add_test(NAME app.audio_controls COMMAND aurora_core_tests "[audio_controls]")
    add_test(NAME app.audio_devices COMMAND aurora_core_tests "[audio_devices]")
    add_test(NAME app.composition COMMAND aurora_core_tests "[composition]")
    add_test(NAME app.delays COMMAND aurora_core_tests "[delays]")
    add_test(NAME app.dispatch COMMAND aurora_core_tests "[dispatch]")
    add_test(NAME app.ext_subs COMMAND aurora_core_tests "[ext_subs]")
    add_test(NAME app.m3u COMMAND aurora_core_tests "[m3u]")
    add_test(NAME app.playback_transport COMMAND aurora_core_tests "[playback_transport]")
    add_test(NAME app.queue_playback COMMAND aurora_core_tests "[queue_playback]")
    add_test(NAME app.recents COMMAND aurora_core_tests "[recents]")
    add_test(NAME app.seek COMMAND aurora_core_tests "[seek]")
    add_test(NAME app.settings_store COMMAND aurora_core_tests "[settings_store]")
    add_test(NAME app.tracks COMMAND aurora_core_tests "[tracks]")
    add_test(NAME app.subtitle_provider COMMAND aurora_core_tests "[subtitle_provider]")
    add_test(NAME app.input_mapping COMMAND aurora_core_tests "[input_mapping]")
    add_test(NAME app.fault_injection COMMAND aurora_core_tests "[fault_injection]")
    add_test(NAME app.activity_policy COMMAND aurora_core_tests "[activity_policy]")
    add_test(NAME app.i18n COMMAND aurora_core_tests "[i18n]")
    add_test(NAME app.locale COMMAND aurora_core_tests "[locale]")
    add_test(NAME app.update_metadata COMMAND aurora_core_tests "[update_metadata]")
    add_test(NAME app.compat_report COMMAND aurora_core_tests "[compat_report]")
    add_test(NAME app.sleep_timer COMMAND aurora_core_tests "[sleep_timer]")
    add_test(NAME platform.android_lifecycle COMMAND aurora_core_tests "[android_lifecycle]")
    add_test(NAME platform.android_intents COMMAND aurora_core_tests "[android_intents]")
    add_test(NAME platform.android_saf COMMAND aurora_core_tests "[android_saf]")
    add_test(NAME platform.audio_focus COMMAND aurora_core_tests "[audio_focus]")
    add_test(NAME platform.media_session COMMAND aurora_core_tests "[media_session]")
    add_test(NAME platform.android_surface COMMAND aurora_core_tests "[android_surface]")
    add_test(NAME platform.android_pip COMMAND aurora_core_tests "[android_pip]")
    add_test(NAME platform.win_paths COMMAND aurora_core_tests "[win_paths]")
    add_test(NAME platform.portable COMMAND aurora_core_tests "[portable]")
    add_test(NAME platform.uri_scheme COMMAND aurora_core_tests "[uri_scheme]")
    add_test(NAME platform.credentials COMMAND aurora_core_tests "[credentials]")
    add_test(NAME platform.macos_bookmarks COMMAND aurora_core_tests "[macos_bookmarks]")
    add_test(NAME platform.linux_portals COMMAND aurora_core_tests "[linux_portals]")
    add_test(NAME platform.desktop_media_session COMMAND aurora_core_tests "[desktop_media_session]")
    add_test(NAME platform.power_inhibit COMMAND aurora_core_tests "[power_inhibit]")
    add_test(NAME persistence.sqlite COMMAND aurora_core_tests "[sqlite]")
    add_test(NAME catalog.catalog_repo COMMAND aurora_core_tests "[catalog_repo]")
    add_test(NAME catalog.metadata COMMAND aurora_core_tests "[metadata]")
    add_test(NAME catalog.library_roots COMMAND aurora_core_tests "[library_roots]")
    add_test(NAME catalog.scanner COMMAND aurora_core_tests "[scanner]")
    add_test(NAME catalog.rescan COMMAND aurora_core_tests "[rescan]")
    add_test(NAME catalog.thumbnails COMMAND aurora_core_tests "[thumbnails]")
    add_test(NAME catalog.watch_history COMMAND aurora_core_tests "[watch_history]")
    add_test(NAME catalog.library_search COMMAND aurora_core_tests "[library_search]")
    add_test(NAME catalog.playlist_store COMMAND aurora_core_tests "[playlist_store]")
    add_test(NAME catalog.data_portability COMMAND aurora_core_tests "[data_portability]")
    add_test(NAME catalog.bookmarks COMMAND aurora_core_tests "[bookmarks]")
    add_test(NAME catalog.net_locations COMMAND aurora_core_tests "[net_locations]")
    add_test(NAME catalog.upnp COMMAND aurora_core_tests "[upnp]")
    add_test(NAME catalog.preview_thumbs COMMAND aurora_core_tests "[preview_thumbs]")
    add_test(NAME catalog.per_file_prefs COMMAND aurora_core_tests "[per_file_prefs]")
    add_test(NAME catalog.tags COMMAND aurora_core_tests "[tags]")
    add_test(NAME catalog.shows COMMAND aurora_core_tests "[shows]")
    add_test(NAME plugins.plugin_manifest COMMAND aurora_core_tests "[plugin_manifest]")
    add_test(NAME plugins.plugin_host COMMAND aurora_core_tests "[plugin_host]")
    add_test(NAME plugins.plugin_broker COMMAND aurora_core_tests "[plugin_broker]")
    add_test(NAME ui.plugin_ui COMMAND aurora_core_tests "[plugin_ui]")
    add_test(NAME ui.onboarding COMMAND aurora_core_tests "[onboarding]")
    add_test(NAME ui.window_modes COMMAND aurora_core_tests "[window_modes]")
    add_test(NAME ui.user_themes COMMAND aurora_core_tests "[user_themes]")
    add_test(NAME ui.seek_preview COMMAND aurora_core_tests "[seek_preview]")
    add_test(NAME playback.audio_only COMMAND aurora_core_tests "[audio_only]")
    add_test(NAME playback.geometry COMMAND aurora_core_tests "[geometry]")
    add_test(NAME playback.render_profiles COMMAND aurora_core_tests "[render_profiles]")
    add_test(NAME playback.frame_export COMMAND aurora_core_tests "[frame_export]")
    add_test(NAME playback.stream_quality COMMAND aurora_core_tests "[stream_quality]")

    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(
            NAME policy.check_pins
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/scripts/check-pins.py"
        )
        add_test(
            NAME policy.check_contrast
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/scripts/check-contrast.py"
        )
        add_test(
            NAME policy.lint_qml_tokens
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/scripts/lint-qml-tokens.py"
        )
        add_test(
            NAME policy.supply_chain_gate
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/scripts/supply-chain-gate.py"
        )
        add_test(
            NAME policy.check_translations
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/scripts/check-translations.py"
        )
        add_custom_target(fixtures
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/fixtures/generate.py"
                    --out "${CMAKE_BINARY_DIR}/fixtures"
            COMMENT "Generating synthetic test fixtures into ${CMAKE_BINARY_DIR}/fixtures"
        )
        add_test(
            NAME fixtures.generate
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/fixtures/generate.py"
                    --out "${CMAKE_BINARY_DIR}/fixtures"
        )
        add_test(
            NAME fixtures.verify
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/fixtures/verify.py"
                    --out "${CMAKE_BINARY_DIR}/fixtures"
        )
        set_tests_properties(fixtures.verify PROPERTIES DEPENDS fixtures.generate)
    endif()
endif()
