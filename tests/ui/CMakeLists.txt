find_package(Qt6 6.5 QUIET COMPONENTS QuickTest)
if(Qt6QuickTest_FOUND)
    foreach(_qml_file IN LISTS AURORA_UI_COMPONENT_QML_FILES)
        get_filename_component(_qml_name "${_qml_file}" NAME)
        set_source_files_properties("${_qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${_qml_name}")
    endforeach()
    foreach(_res_file IN LISTS AURORA_UI_ICON_RESOURCES)
        get_filename_component(_res_name "${_res_file}" NAME)
        set_source_files_properties("${_res_file}" PROPERTIES QT_RESOURCE_ALIAS "src/ui/qml/assets/icons/${_res_name}")
    endforeach()

    qt_add_executable(aurora_qml_components_tests
        test_qml_components.cpp
    )
    qt_add_qml_module(aurora_qml_components_tests
        URI Aurora.Ui
        VERSION 1.0
        RESOURCE_PREFIX /qt/qml
        SOURCES
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/Theme.hpp
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/Theme.cpp
        QML_FILES
            ${AURORA_UI_COMPONENT_QML_FILES}
        RESOURCES
            ${AURORA_UI_ICON_RESOURCES}
    )
    target_include_directories(aurora_qml_components_tests
        PRIVATE
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/include
            ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge
            ${AURORA_TOKENS_GEN_DIR}
    )
    target_compile_definitions(aurora_qml_components_tests
        PRIVATE
            QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    )
    target_link_libraries(aurora_qml_components_tests
        PRIVATE
            Qt6::Core
            Qt6::Gui
            Qt6::Qml
            Qt6::Quick
            Qt6::QuickTest
    )
    aurora_set_compiler_warnings(aurora_qml_components_tests)
    add_test(NAME ui.qml_components COMMAND aurora_qml_components_tests)
    set_tests_properties(ui.qml_components PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endif()

add_subdirectory(layout)
add_subdirectory(transport)
add_subdirectory(open_file)
add_subdirectory(dragdrop)
add_subdirectory(shortcuts)
add_subdirectory(fullscreen)
add_subdirectory(window_geometry)
add_subdirectory(error_ui)
add_subdirectory(preferences)
add_subdirectory(queue_ui)
add_subdirectory(library_ui)
add_subdirectory(menus)
add_subdirectory(a11y)
add_subdirectory(gesture_arbiter)
