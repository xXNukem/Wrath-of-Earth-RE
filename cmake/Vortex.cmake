include(FetchContent)
# Keep dependency test options local to this function.
function(woe_add_vortex)
    set(BUILD_TESTING OFF)
    set(VORTEX_ENABLE_SDL3 OFF)
    # IM-010 currently lives in the authorized local Vortex checkout.
    if(NOT FETCHCONTENT_SOURCE_DIR_VORTEX AND EXISTS
       "${PROJECT_SOURCE_DIR}/../VortexEngine/include/vortex/render/first_person/walls/vertical_spans.h")
        set(FETCHCONTENT_SOURCE_DIR_VORTEX "${PROJECT_SOURCE_DIR}/../VortexEngine")
    endif()
    FetchContent_Declare(vortex
        GIT_REPOSITORY https://github.com/xXNukem/Vortex-Engine.git
        GIT_TAG acf4e69ff634ea7b9f10ce2f47d09f91136d737d
    )
    FetchContent_MakeAvailable(vortex)
    if(NOT EXISTS "${vortex_SOURCE_DIR}/include/vortex/render/first_person/walls/vertical_spans.h")
        message(FATAL_ERROR "IM-010 requires the Vortex vertical span extension. Set FETCHCONTENT_SOURCE_DIR_VORTEX to the updated checkout.")
    endif()
endfunction()
woe_add_vortex()
