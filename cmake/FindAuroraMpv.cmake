# Finds libmpv and defines the Aurora::mpv imported target.
# ONLY src/playback/mpv/ may link Aurora::mpv.

set(AURORA_MPV_ROOT "" CACHE PATH "Optional root directory containing include/mpv/client.h and lib/")

find_package(PkgConfig QUIET)
if(PkgConfig_FOUND AND NOT AURORA_MPV_ROOT AND NOT WIN32)
    pkg_check_modules(PC_MPV QUIET IMPORTED_TARGET mpv)
endif()

if(TARGET PkgConfig::PC_MPV)
    if(NOT TARGET Aurora::mpv)
        add_library(Aurora::mpv INTERFACE IMPORTED)
        target_link_libraries(Aurora::mpv INTERFACE PkgConfig::PC_MPV)
    endif()
    set(AuroraMpv_FOUND TRUE)
    return()
endif()

set(_AURORA_MPV_HINTS "${AURORA_MPV_ROOT}")
if(WIN32 AND NOT AURORA_MPV_ROOT)
    list(APPEND _AURORA_MPV_HINTS "C:/msys64/ucrt64")
endif()

find_path(AURORA_MPV_INCLUDE_DIR
    NAMES mpv/client.h
    HINTS ${_AURORA_MPV_HINTS}
    PATH_SUFFIXES include
)

find_library(AURORA_MPV_LIBRARY
    NAMES mpv libmpv mpv-2 libmpv.dll.a
    HINTS ${_AURORA_MPV_HINTS}
    PATH_SUFFIXES lib lib64 bin
)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(AuroraMpv
    REQUIRED_VARS AURORA_MPV_INCLUDE_DIR AURORA_MPV_LIBRARY
)

if(AuroraMpv_FOUND AND NOT TARGET Aurora::mpv)
    add_library(Aurora::mpv UNKNOWN IMPORTED)
    set_target_properties(Aurora::mpv PROPERTIES
        IMPORTED_LOCATION "${AURORA_MPV_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${AURORA_MPV_INCLUDE_DIR}"
    )
endif()
