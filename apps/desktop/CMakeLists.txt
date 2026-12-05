qt_add_executable(aurora_desktop
    main.cpp
)

qt_add_qml_module(aurora_desktop
    URI Aurora.Ui
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        ${CMAKE_SOURCE_DIR}/src/ui/qml/Main.qml
        ${CMAKE_SOURCE_DIR}/src/ui/qml/PlayerScreen.qml
        ${CMAKE_SOURCE_DIR}/src/ui/qml/LibraryScreen.qml
        ${CMAKE_SOURCE_DIR}/src/ui/qml/SettingsScreen.qml
)

target_link_libraries(aurora_desktop
    PRIVATE
        aurora_app_core
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
)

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
endif()
