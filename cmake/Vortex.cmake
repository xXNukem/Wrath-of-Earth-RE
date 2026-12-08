include(FetchContent)
# Keep dependency test options local to this function.
function(woe_add_vortex)
    set(BUILD_TESTING OFF)
    set(VORTEX_ENABLE_SDL3 ON)
    FetchContent_Declare(vortex
        GIT_REPOSITORY https://github.com/xXNukem/Vortex-Engine.git
        GIT_TAG da31a9459618b1aa13149102e6edba7ba417cd04
    )
    FetchContent_MakeAvailable(vortex)
    if(NOT EXISTS "${vortex_SOURCE_DIR}/include/vortex/render/first_person/raycast/tabulated_projection.h")
        message(FATAL_ERROR "The renderer requires Vortex tabulated grid projection. Set FETCHCONTENT_SOURCE_DIR_VORTEX to the updated checkout.")
    endif()
endfunction()
woe_add_vortex()
