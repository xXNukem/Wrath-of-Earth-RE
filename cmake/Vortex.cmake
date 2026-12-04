include(FetchContent)
# Keep dependency test options local to this function.
function(woe_add_vortex)
    set(BUILD_TESTING OFF)
    set(VORTEX_ENABLE_SDL3 OFF)
    FetchContent_Declare(vortex
        GIT_REPOSITORY https://github.com/xXNukem/Vortex-Engine.git
        GIT_TAG 9492fc83032d3ea43a4abebd19d123c9b9e9dcc9
    )
    FetchContent_MakeAvailable(vortex)
endfunction()
woe_add_vortex()
