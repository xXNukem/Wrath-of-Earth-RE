include(FetchContent)
# Keep dependency test options local to this function.
function(woe_add_vortex)
    set(BUILD_TESTING OFF)
    set(VORTEX_ENABLE_SDL3 ON)
    FetchContent_Declare(vortex
        GIT_REPOSITORY https://github.com/xXNukem/Vortex-Engine.git
        GIT_TAG b1fd186fc00092889eaa7eec8394f53a82b70be9
    )
    FetchContent_MakeAvailable(vortex)
    if(NOT EXISTS "${vortex_SOURCE_DIR}/include/vortex/core/geometry/incremental_line.h")
        message(FATAL_ERROR "IM-023D requires incremental lines. Configure with -DFETCHCONTENT_SOURCE_DIR_VORTEX=/path/to/updated/VortexEngine.")
    endif()
    if(NOT EXISTS "${vortex_SOURCE_DIR}/include/vortex/core/graphics/integer_line.h")
        message(FATAL_ERROR "IM-019C requires the Vortex checkout with integer lines and inset overlays. Set FETCHCONTENT_SOURCE_DIR_VORTEX to that checkout.")
    endif()
    if(NOT EXISTS "${vortex_SOURCE_DIR}/include/vortex/render/first_person/raycast/projected_segment.h")
        message(FATAL_ERROR "IM-017 requires the Vortex projected-segment extension. Configure with -DFETCHCONTENT_SOURCE_DIR_VORTEX=/path/to/updated/VortexEngine.")
    endif()
    if(NOT EXISTS "${vortex_SOURCE_DIR}/include/vortex/core/geometry/sliding_opening.h")
        message(FATAL_ERROR "IM-017C requires the Vortex Core sliding-opening extension.")
    endif()
endfunction()
woe_add_vortex()
