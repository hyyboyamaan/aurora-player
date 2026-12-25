qt_add_executable(aurora_gesture_arbiter_tests
    ../test_gesture_arbiter.cpp
    ${CMAKE_SOURCE_DIR}/src/ui/bridge/include/aurora/ui/bridge/GestureArbiter.hpp
    ${CMAKE_SOURCE_DIR}/src/ui/bridge/GestureArbiter.cpp
)
target_include_directories(aurora_gesture_arbiter_tests
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src/ui/bridge/include
)
target_link_libraries(aurora_gesture_arbiter_tests
    PRIVATE
        Qt6::Core
        Qt6::Test
)
aurora_set_compiler_warnings(aurora_gesture_arbiter_tests)
add_test(NAME ui.gesture_arbiter COMMAND aurora_gesture_arbiter_tests)
