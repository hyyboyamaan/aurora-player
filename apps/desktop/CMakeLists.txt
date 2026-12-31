find_package(Python3 COMPONENTS Interpreter REQUIRED)

set(AURORA_TOKENS_JSON "${CMAKE_SOURCE_DIR}/src/ui/qml/theme/tokens.json")
set(AURORA_TOKENS_GEN_SCRIPT "${CMAKE_SOURCE_DIR}/tools/scripts/generate-tokens.py")
set(AURORA_TOKENS_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(AURORA_TOKENS_GEN_HPP "${AURORA_TOKENS_GEN_DIR}/aurora/ui/bridge/DesignTokensData.hpp")

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${AURORA_TOKENS_JSON}"
    "${AURORA_TOKENS_GEN_SCRIPT}"
)
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${AURORA_TOKENS_GEN_SCRIPT}"
            --input "${AURORA_TOKENS_JSON}"
            --output "${AURORA_TOKENS_GEN_HPP}"
    RESULT_VARIABLE _aurora_tokens_rc
)
if(NOT _aurora_tokens_rc EQUAL 0)
    message(FATAL_ERROR "Failed to generate DesignTokensData.hpp from tokens.json")
endif()

qt_add_executable(aurora_desktop
    main.cpp
    ${CMAKE_SOURCE_DIR}/src/platform/include/aurora/platform/QtFileOpener.hpp
    ${CMAKE_SOURCE_DIR}/src/platform/QtFileOpener.cpp
    ${CMAKE_SOURCE_DIR}/src/app/qt/include/aurora/app/qt/QtSingleInstanceChannel.hpp
    ${CMAKE_SOURCE_DIR}/src/app/qt/QtSingleInstanceChannel.cpp
)

set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/ui/qml/Main.qml
    PROPERTIES QT_RESOURCE_ALIAS Main.qml
)
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/ui/qml/PlayerScreen.qml
    PROPERTIES QT_RESOURCE_ALIAS PlayerScreen.qml
)
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/ui/qml/LibraryScreen.qml
    PROPERTIES QT_RESOURCE_ALIAS LibraryScreen.qml
)
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/ui/qml/SettingsScreen.qml
    PROPERTIES QT_RESOURCE_ALIAS SettingsScreen.qml
)
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/ui/qml/TvPlayerShell.qml
    PROPERTIES QT_RESOURCE_ALIAS TvPlayerShell.qml
)
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/ui/qml/PluginsSettingsPage.qml
    PROPERTIES QT_RESOURCE_ALIAS PluginsSettingsPage.qml
)
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/ui/qml/OnboardingSheet.qml
    PROPERTIES QT_RESOURCE_ALIAS OnboardingSheet.qml
)
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/ui/qml/MiniPlayerBar.qml
    PROPERTIES QT_RESOURCE_ALIAS MiniPlayerBar.qml
)
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/ui/qml/SleepTimerMenu.qml
    PROPERTIES QT_RESOURCE_ALIAS SleepTimerMenu.qml
)
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/src/ui/qml/AutoplayOverlay.qml
    PROPERTIES QT_RESOURCE_ALIAS AutoplayOverlay.qml
)

set(AURORA_UI_COMPONENT_QML_FILES
    ${CMAKE_SOURCE_DIR}/src/ui/qml/SeekPreviewPopup.qml
    ${CMAKE_SOURCE_DIR}/src/ui/qml/components/AuroraIcon.qml
    ${CMAKE_SOURCE_DIR}/src/ui/qml/components/AuroraIconButton.qml
    ${CMAKE_SOURCE_DIR}/src/ui/qml/components/AuroraButton.qml
    ${CMAKE_SOURCE_DIR}/src/ui/qml/components/AuroraSlider.qml
    ${CMAKE_SOURCE_DIR}/src/ui/qml/components/AuroraToggle.qml
    ${CMAKE_SOURCE_DIR}/src/ui/qml/components/AuroraMenuItem.qml
    ${CMAKE_SOURCE_DIR}/src/ui/qml/components/AuroraMenu.qml
    ${CMAKE_SOURCE_DIR}/src/ui/qml/components/AuroraTooltip.qml
    ${CMAKE_SOURCE_DIR}/src/ui/qml/components/AuroraBanner.qml
    ${CMAKE_SOURCE_DIR}/src/ui/qml/components/AuroraToast.qml
    ${CMAKE_SOURCE_DIR}/src/ui/qml/components/AuroraDialog.qml
    ${CMAKE_SOURCE_DIR}/src/ui/qml/components/AuroraListRow.qml
    ${CMAKE_SOURCE_DIR}/src/ui/qml/components/AuroraQueuePanel.qml
    ${CMAKE_SOURCE_DIR}/src/ui/qml/components/AuroraTouchOverlay.qml
)
foreach(_qml_file IN LISTS AURORA_UI_COMPONENT_QML_FILES)
    get_filename_component(_qml_name "${_qml_file}" NAME)
    set_source_files_properties("${_qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${_qml_name}")
endforeach()

set(AURORA_UI_ICON_RESOURCES
    ${CMAKE_SOURCE_DIR}/src/ui/qml/assets/icons/play.svg
    ${CMAKE_SOURCE_DIR}/src/ui/qml/assets/icons/pause.svg
    ${CMAKE_SOURCE_DIR}/src/ui/qml/assets/icons/previous.svg
    ${CMAKE_SOURCE_DIR}/src/ui/qml/assets/icons/next.svg
    ${CMAKE_SOURCE_DIR}/src/ui/qml/assets/icons/skip-back.svg
    ${CMAKE_SOURCE_DIR}/src/ui/qml/assets/icons/skip-forward.svg
    ${CMAKE_SOURCE_DIR}/src/ui/qml/assets/icons/volume.svg
    ${CMAKE_SOURCE_DIR}/src/ui/qml/assets/icons/mute.svg
    ${CMAKE_SOURCE_DIR}/src/ui/qml/assets/icons/folder.svg
    ${CMAKE_SOURCE_DIR}/src/ui/qml/assets/icons/close.svg
    ${CMAKE_SOURCE_DIR}/src/ui/qml/assets/icons/check.svg
    ${CMAKE_SOURCE_DIR}/src/ui/qml/assets/icons/info.svg
    ${CMAKE_SOURCE_DIR}/src/ui/qml/assets/icons/warning.svg
    ${CMAKE_SOURCE_DIR}/src/ui/qml/assets/icons/chevron-right.svg
)
foreach(_res_file IN LISTS AURORA_UI_ICON_RESOURCES)
    get_filename_component(_res_name "${_res_file}" NAME)
    set_source_files_properties("${_res_file}" PROPERTIES QT_RESOURCE_ALIAS "src/ui/qml/assets/icons/${_res_name}")
endforeach()

set(AURORA_UI_EXTRA_QML_FILES "")
if(AURORA_ENABLE_DEV_GALLERY)
    set_source_files_properties(
        ${CMAKE_SOURCE_DIR}/src/ui/qml/ComponentGalleryScreen.qml
        PROPERTIES QT_RESOURCE_ALIAS ComponentGalleryScreen.qml
    )
    list(APPEND AURORA_UI_EXTRA_QML_FILES ${CMAKE_SOURCE_DIR}/src/ui/qml/ComponentGalleryScreen.qml)
endif()

qt_add_qml_module(aurora_desktop
    URI Aurora.Ui
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    SOURCES
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/AppViewModel.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/AppViewModel.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/ErrorFeedback.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/ErrorFeedback.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/GestureArbiter.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/GestureArbiter.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/PlaybackViewModel.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/PlaybackViewModel.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/PreferencesViewModel.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/PreferencesViewModel.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/LibraryListModel.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/LibraryListModel.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/QueueListModel.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/QueueListModel.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/ShortcutController.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/ShortcutController.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/SeekPreviewBridge.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/SeekPreviewBridge.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/Theme.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/Theme.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/VideoSurface.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/VideoSurface.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/WindowGeometry.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/WindowGeometry.cpp
    QML_FILES
        ${CMAKE_SOURCE_DIR}/src/ui/qml/Main.qml
        ${CMAKE_SOURCE_DIR}/src/ui/qml/PlayerScreen.qml
        ${CMAKE_SOURCE_DIR}/src/ui/qml/LibraryScreen.qml
        ${CMAKE_SOURCE_DIR}/src/ui/qml/SettingsScreen.qml
        ${CMAKE_SOURCE_DIR}/src/ui/qml/TvPlayerShell.qml
        ${CMAKE_SOURCE_DIR}/src/ui/qml/PluginsSettingsPage.qml
        ${CMAKE_SOURCE_DIR}/src/ui/qml/OnboardingSheet.qml
        ${CMAKE_SOURCE_DIR}/src/ui/qml/MiniPlayerBar.qml
        ${CMAKE_SOURCE_DIR}/src/ui/qml/SleepTimerMenu.qml
        ${CMAKE_SOURCE_DIR}/src/ui/qml/AutoplayOverlay.qml
        ${AURORA_UI_COMPONENT_QML_FILES}
        ${AURORA_UI_EXTRA_QML_FILES}
    RESOURCES
        ${AURORA_UI_ICON_RESOURCES}
)

target_include_directories(aurora_desktop
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src/platform/include
        ${CMAKE_SOURCE_DIR}/src/app/qt/include
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge
        ${AURORA_TOKENS_GEN_DIR}
)

target_link_libraries(aurora_desktop
    PRIVATE
        aurora_app_core
        aurora_catalog
        Qt6::Core
        Qt6::Gui
        Qt6::Network
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::OpenGL
)

if(AURORA_BUILD_MPV)
    target_link_libraries(aurora_desktop PRIVATE aurora_mpv)
    target_compile_definitions(aurora_desktop PRIVATE AURORA_HAS_MPV=1)
endif()

target_compile_definitions(aurora_desktop
    PRIVATE
        AURORA_APP_ID="${AURORA_APP_ID}"
        AURORA_DISPLAY_NAME="${AURORA_DISPLAY_NAME}"
)

if(AURORA_ENABLE_DEV_GALLERY)
    target_compile_definitions(aurora_desktop PRIVATE AURORA_HAS_DEV_GALLERY=1)
endif()

if(APPLE)
    set_target_properties(aurora_desktop PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/packaging/macos/Info.plist.in"
    )
endif()

aurora_set_compiler_warnings(aurora_desktop)

if(AURORA_BUILD_TESTS)
    add_test(NAME ui.shell_smoke COMMAND aurora_desktop)
    set_tests_properties(ui.shell_smoke PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;AURORA_SMOKE_TEST_EXIT=1"
    )

    find_package(Qt6 6.5 QUIET COMPONENTS Test)
    if(Qt6Test_FOUND)
        qt_add_executable(aurora_viewmodel_tests
            ${CMAKE_SOURCE_DIR}/tests/ui/test_viewmodel.cpp
            ${CMAKE_SOURCE_DIR}/tests/playback/support/MockEngine.cpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/AppViewModel.hpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/AppViewModel.cpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/PlaybackViewModel.hpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/PlaybackViewModel.cpp
        )
        target_include_directories(aurora_viewmodel_tests
            PRIVATE
                ${CMAKE_SOURCE_DIR}/src/ui/bridge/include
                ${CMAKE_SOURCE_DIR}/tests/playback
        )
        target_link_libraries(aurora_viewmodel_tests
            PRIVATE
                aurora_app_core
                Qt6::Core
                Qt6::Qml
                Qt6::Test
        )
        aurora_set_compiler_warnings(aurora_viewmodel_tests)
        add_test(NAME ui.viewmodel COMMAND aurora_viewmodel_tests)

        qt_add_executable(aurora_theme_tests
            ${CMAKE_SOURCE_DIR}/tests/ui/test_theme.cpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/Theme.hpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/Theme.cpp
        )
        target_include_directories(aurora_theme_tests
            PRIVATE
                ${CMAKE_SOURCE_DIR}/src/ui/bridge/include
                ${AURORA_TOKENS_GEN_DIR}
        )
        target_link_libraries(aurora_theme_tests
            PRIVATE
                Qt6::Core
                Qt6::Gui
                Qt6::Qml
                Qt6::Test
        )
        aurora_set_compiler_warnings(aurora_theme_tests)
        add_test(NAME ui.theme COMMAND aurora_theme_tests)
        set_tests_properties(ui.theme PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        )
        add_test(NAME ui.reduced_motion COMMAND aurora_theme_tests reducedMotionSettingZeroesDurations)
        set_tests_properties(ui.reduced_motion PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        )

        add_subdirectory(${CMAKE_SOURCE_DIR}/tests/ui ${CMAKE_BINARY_DIR}/tests/ui)
    endif()

    if(AURORA_BUILD_MPV)
        qt_add_executable(aurora_render_smoke_tests
            ${CMAKE_SOURCE_DIR}/tests/ui/test_render_smoke.cpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/PlaybackViewModel.hpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/PlaybackViewModel.cpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/VideoSurface.hpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/VideoSurface.cpp
        )
        target_include_directories(aurora_render_smoke_tests
            PRIVATE
                ${CMAKE_SOURCE_DIR}/src/ui/bridge/include
        )
        target_compile_definitions(aurora_render_smoke_tests
            PRIVATE
                AURORA_FIXTURES_DIR="${CMAKE_BINARY_DIR}/fixtures"
        )
        target_link_libraries(aurora_render_smoke_tests
            PRIVATE
                aurora_app_core
                aurora_mpv
                Qt6::Core
                Qt6::Gui
                Qt6::Qml
                Qt6::Quick
                Qt6::OpenGL
        )
        aurora_set_compiler_warnings(aurora_render_smoke_tests)
        add_test(NAME ui.render_smoke COMMAND aurora_render_smoke_tests)
        set_tests_properties(ui.render_smoke PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=windows"
            LABELS "needs-hw;interactive-session-only"
            TIMEOUT 30
        )

        qt_add_executable(aurora_render_lifecycle_tests
            ${CMAKE_SOURCE_DIR}/tests/ui/test_render_lifecycle.cpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/PlaybackViewModel.hpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/PlaybackViewModel.cpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/VideoSurface.hpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/VideoSurface.cpp
        )
        target_include_directories(aurora_render_lifecycle_tests
            PRIVATE
                ${CMAKE_SOURCE_DIR}/src/ui/bridge/include
        )
        target_link_libraries(aurora_render_lifecycle_tests
            PRIVATE
                aurora_app_core
                aurora_mpv
                Qt6::Core
                Qt6::Gui
                Qt6::Qml
                Qt6::Quick
                Qt6::OpenGL
                Qt6::Test
        )
        aurora_set_compiler_warnings(aurora_render_lifecycle_tests)
        add_test(NAME ui.render_lifecycle COMMAND aurora_render_lifecycle_tests)
        set_tests_properties(ui.render_lifecycle PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        )

        qt_add_executable(aurora_render_stress_tests
            ${CMAKE_SOURCE_DIR}/tests/ui/test_render_stress.cpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/PlaybackViewModel.hpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/PlaybackViewModel.cpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/VideoSurface.hpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/VideoSurface.cpp
        )
        target_include_directories(aurora_render_stress_tests
            PRIVATE
                ${CMAKE_SOURCE_DIR}/src/ui/bridge/include
        )
        target_compile_definitions(aurora_render_stress_tests
            PRIVATE
                AURORA_FIXTURES_DIR="${CMAKE_BINARY_DIR}/fixtures"
        )
        target_link_libraries(aurora_render_stress_tests
            PRIVATE
                aurora_app_core
                aurora_mpv
                Qt6::Core
                Qt6::Gui
                Qt6::Qml
                Qt6::Quick
                Qt6::OpenGL
        )
        aurora_set_compiler_warnings(aurora_render_stress_tests)
        add_test(NAME ui.render_stress COMMAND aurora_render_stress_tests)
        set_tests_properties(ui.render_stress PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=windows"
            LABELS "needs-hw;interactive-session-only"
            TIMEOUT 45
        )
    endif()

    if(AURORA_BUILD_MPV)
        if(WIN32)
            add_test(NAME ui.e2e_smoke
                COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File
                    ${CMAKE_SOURCE_DIR}/tools/scripts/e2e-smoke.ps1
                    -Executable $<TARGET_FILE:aurora_desktop>
                    -BuildDir ${CMAKE_BINARY_DIR}
            )
        else()
            add_test(NAME ui.e2e_smoke
                COMMAND $<TARGET_FILE:aurora_desktop> --e2e-smoke
            )
        endif()
        set_tests_properties(ui.e2e_smoke PROPERTIES
            LABELS "needs-hw;interactive-session-only"
            TIMEOUT 60
        )
    endif()
endif()
