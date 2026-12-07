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

qt_add_qml_module(aurora_desktop
    URI Aurora.Ui
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    SOURCES
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/AppViewModel.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/AppViewModel.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/PlaybackViewModel.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/PlaybackViewModel.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/Theme.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/Theme.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/VideoSurface.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/VideoSurface.cpp
    QML_FILES
        ${CMAKE_SOURCE_DIR}/src/ui/qml/Main.qml
        ${CMAKE_SOURCE_DIR}/src/ui/qml/PlayerScreen.qml
        ${CMAKE_SOURCE_DIR}/src/ui/qml/LibraryScreen.qml
        ${CMAKE_SOURCE_DIR}/src/ui/qml/SettingsScreen.qml
)

target_include_directories(aurora_desktop
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge
        ${AURORA_TOKENS_GEN_DIR}
)

target_link_libraries(aurora_desktop
    PRIVATE
        aurora_app_core
        Qt6::Core
        Qt6::Gui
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
