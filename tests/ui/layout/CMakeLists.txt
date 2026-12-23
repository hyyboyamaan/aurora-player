foreach(_qml_file IN LISTS AURORA_UI_COMPONENT_QML_FILES)
    get_filename_component(_qml_name "${_qml_file}" NAME)
    set_source_files_properties("${_qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${_qml_name}")
endforeach()
foreach(_res_file IN LISTS AURORA_UI_ICON_RESOURCES)
    get_filename_component(_res_name "${_res_file}" NAME)
    set_source_files_properties("${_res_file}" PROPERTIES QT_RESOURCE_ALIAS "src/ui/qml/assets/icons/${_res_name}")
endforeach()
set_source_files_properties("${CMAKE_SOURCE_DIR}/src/ui/qml/PlayerScreen.qml"
                            PROPERTIES QT_RESOURCE_ALIAS "PlayerScreen.qml")

qt_add_executable(aurora_player_layout_tests
    ../test_player_layout.cpp
)
qt_add_qml_module(aurora_player_layout_tests
    URI Aurora.Ui
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    SOURCES
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/AppViewModel.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/AppViewModel.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/PlaybackViewModel.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/PlaybackViewModel.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/QueueListModel.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/QueueListModel.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/ShortcutController.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/ShortcutController.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/Theme.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/Theme.cpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/VideoSurface.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/VideoSurface.cpp
    QML_FILES
        ${CMAKE_SOURCE_DIR}/src/ui/qml/PlayerScreen.qml
        ${AURORA_UI_COMPONENT_QML_FILES}
    RESOURCES
        ${AURORA_UI_ICON_RESOURCES}
)
target_include_directories(aurora_player_layout_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge
        ${AURORA_TOKENS_GEN_DIR}
)
target_link_libraries(aurora_player_layout_tests
    PRIVATE
        aurora_app_core
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::OpenGL
        Qt6::Test
)
aurora_set_compiler_warnings(aurora_player_layout_tests)
add_test(NAME ui.player_layout COMMAND aurora_player_layout_tests)
set_tests_properties(ui.player_layout PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)
