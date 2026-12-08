qt_add_executable(aurora_window_geometry_tests
    ../test_window_geometry.cpp
)
qt_add_qml_module(aurora_window_geometry_tests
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
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/WindowGeometry.hpp
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/WindowGeometry.cpp
)
target_include_directories(aurora_window_geometry_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge
        ${AURORA_TOKENS_GEN_DIR}
)
target_link_libraries(aurora_window_geometry_tests
    PRIVATE
        aurora_app_core
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::OpenGL
        Qt6::Test
)
aurora_set_compiler_warnings(aurora_window_geometry_tests)
add_test(NAME ui.window_geometry COMMAND aurora_window_geometry_tests)
set_tests_properties(ui.window_geometry PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    LABELS "needs-hw;interactive-session-only"
)
