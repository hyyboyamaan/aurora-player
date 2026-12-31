add_library(aurora_mpv STATIC
    MpvError.cpp
    MpvEventMapper.cpp
    MpvEventPump.cpp
    MpvPropertyTable.cpp
    MpvVideoRenderer.cpp
    MpvEngine.cpp
    MpvPreviewDecoder.cpp
)
target_include_directories(aurora_mpv
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_SOURCE_DIR}/src/catalog/include"
)
# PRIVATE linkage ensures <mpv/client.h> never leaks outside src/playback/mpv/.
target_link_libraries(aurora_mpv
    PUBLIC
        aurora_playback_interface
    PRIVATE
        Aurora::mpv
)
aurora_set_compiler_warnings(aurora_mpv)

add_executable(mpv_link_test
    mpv_link_test.cpp
)
target_link_libraries(mpv_link_test
    PRIVATE
        Aurora::mpv
)
aurora_set_compiler_warnings(mpv_link_test)

if(AURORA_BUILD_TESTS)
    add_test(NAME playback.mpv_link COMMAND mpv_link_test)

    add_executable(aurora_mpv_tests
        ${CMAKE_SOURCE_DIR}/tests/playback/test_mpv_lifecycle.cpp
        ${CMAKE_SOURCE_DIR}/tests/playback/test_mpv_contract.cpp
    )
    target_include_directories(aurora_mpv_tests
        PRIVATE
            ${CMAKE_SOURCE_DIR}/tests/playback
    )
    target_compile_definitions(aurora_mpv_tests
        PRIVATE
            AURORA_FIXTURES_DIR="${CMAKE_BINARY_DIR}/fixtures"
    )
    target_link_libraries(aurora_mpv_tests
        PRIVATE
            aurora_mpv
            Catch2::Catch2WithMain
    )
    aurora_set_compiler_warnings(aurora_mpv_tests)
    if(CMAKE_CXX_FLAGS MATCHES "-fsanitize=[^ ]*(address|undefined)")
        target_compile_definitions(aurora_mpv_tests PRIVATE AURORA_SANITIZER_ASAN_OR_UBSAN=1)
    elseif(CMAKE_CXX_FLAGS MATCHES "-fsanitize=[^ ]*thread")
        target_compile_definitions(aurora_mpv_tests PRIVATE AURORA_SANITIZER_TSAN=1)
    endif()

    add_test(NAME playback.mpv_lifecycle COMMAND aurora_mpv_tests "[mpv_lifecycle]")
    add_test(NAME playback.mpv_contract COMMAND aurora_mpv_tests "[engine_contract]")
    add_test(NAME playback.mpv_contract_fault_injection COMMAND aurora_mpv_tests "[.fault_injection]")

    add_executable(aurora_mpv_integration_tests
        ${CMAKE_SOURCE_DIR}/tests/playback/test_mpv_integration.cpp
    )
    target_include_directories(aurora_mpv_integration_tests
        PRIVATE
            ${CMAKE_SOURCE_DIR}/tests/playback
    )
    target_compile_definitions(aurora_mpv_integration_tests
        PRIVATE
            AURORA_FIXTURES_DIR="${CMAKE_BINARY_DIR}/fixtures"
            AURORA_SCENARIO_TIMINGS_PATH="${CMAKE_BINARY_DIR}/playback_scenario_timings.json"
    )
    if(CMAKE_CXX_FLAGS MATCHES "-fsanitize=[^ ]*(address|undefined)")
        target_compile_definitions(aurora_mpv_integration_tests
            PRIVATE AURORA_SANITIZER_ASAN_OR_UBSAN=1)
    elseif(CMAKE_CXX_FLAGS MATCHES "-fsanitize=[^ ]*thread")
        target_compile_definitions(aurora_mpv_integration_tests
            PRIVATE AURORA_SANITIZER_TSAN=1)
    endif()
    target_link_libraries(aurora_mpv_integration_tests
        PRIVATE
            aurora_mpv
            aurora_app_core
            Catch2::Catch2WithMain
    )
    aurora_set_compiler_warnings(aurora_mpv_integration_tests)

    add_test(NAME playback.mpv_integration COMMAND aurora_mpv_integration_tests "[mpv_integration]")
    add_test(NAME playback.mpv_wait_fault_injection COMMAND aurora_mpv_integration_tests "[.fault_injection]")
endif()
