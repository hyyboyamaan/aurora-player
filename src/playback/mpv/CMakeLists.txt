add_executable(mpv_link_test
    mpv_link_test.cpp
)

# PRIVATE linkage ensures <mpv/client.h> never leaks outside src/playback/mpv/.
target_link_libraries(mpv_link_test
    PRIVATE
        Aurora::mpv
)

aurora_set_compiler_warnings(mpv_link_test)

if(AURORA_BUILD_TESTS)
    add_test(NAME playback.mpv_link COMMAND mpv_link_test)
endif()
