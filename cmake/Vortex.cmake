include(FetchContent)
# Keep dependency test options local to this function.
function(woe_add_vortex)
    set(BUILD_TESTING OFF)
    set(VORTEX_ENABLE_SDL3 ON)
    FetchContent_Declare(vortex
        GIT_REPOSITORY https://github.com/xXNukem/Vortex-Engine.git
        GIT_TAG c2f5e352becab0118162183288fe2ff58a0e44ac
    )
    FetchContent_MakeAvailable(vortex)
    if(NOT EXISTS "${vortex_SOURCE_DIR}/include/vortex/render/first_person/raycast/projected_segment.h")
        message(FATAL_ERROR "IM-017 requires the Vortex projected-segment extension. Configure with -DFETCHCONTENT_SOURCE_DIR_VORTEX=/path/to/updated/VortexEngine.")
    endif()
    if(NOT EXISTS "${vortex_SOURCE_DIR}/include/vortex/core/geometry/sliding_opening.h")
        message(FATAL_ERROR "IM-017C requires the Vortex Core sliding-opening extension.")
    endif()
endfunction()
woe_add_vortex()
