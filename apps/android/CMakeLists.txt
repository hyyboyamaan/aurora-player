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

qt_add_executable(aurora_android MANUAL_FINALIZATION
    main.cpp
    ${CMAKE_SOURCE_DIR}/src/platform/include/aurora/platform/QtFileOpener.hpp
    ${CMAKE_SOURCE_DIR}/src/platform/QtFileOpener.cpp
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

set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml")

qt_add_qml_module(aurora_android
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
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/QueueListModel.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/QueueListModel.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/ShortcutController.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/ShortcutController.cpp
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
        ${AURORA_UI_COMPONENT_QML_FILES}
    RESOURCES
        ${AURORA_UI_ICON_RESOURCES}
)

target_include_directories(aurora_android
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src/platform/include
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge
        ${AURORA_TOKENS_GEN_DIR}
)

target_link_libraries(aurora_android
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
    target_link_libraries(aurora_android PRIVATE aurora_mpv)
    target_compile_definitions(aurora_android PRIVATE AURORA_HAS_MPV=1)
endif()

target_compile_definitions(aurora_android
    PRIVATE
        AURORA_APP_ID="${AURORA_APP_ID}"
        AURORA_DISPLAY_NAME="${AURORA_DISPLAY_NAME}"
)

set_target_properties(aurora_android PROPERTIES
    QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android-package"
    QT_ANDROID_TARGET_SDK_VERSION 35
    QT_ANDROID_MIN_SDK_VERSION 26
    QT_ANDROID_VERSION_CODE 1
    QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
)

aurora_set_compiler_warnings(aurora_android)
qt_finalize_executable(aurora_android)

add_custom_target(aurora_patch_android_json
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/scripts/patch-android-deploy-json.py"
            "${CMAKE_CURRENT_BINARY_DIR}/android-aurora_android-deployment-settings.json"
    COMMENT "Stripping app-internal QML import paths for Qt 6.6 androiddeployqt"
)
if(TARGET apk)
    add_dependencies(apk aurora_patch_android_json)
endif()
if(TARGET aab)
    add_dependencies(aab aurora_patch_android_json)
endif()
