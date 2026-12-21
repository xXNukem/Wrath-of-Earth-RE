include(FetchContent)
# Keep dependency test options local to this function.
function(woe_add_vortex)
    set(BUILD_TESTING OFF)
    set(VORTEX_ENABLE_SDL3 ON)
    if(NOT DEFINED VORTEX_ENABLE_FM)
        set(VORTEX_ENABLE_FM ON)
    endif()
    if(NOT FETCHCONTENT_SOURCE_DIR_VORTEX AND EXISTS "${PROJECT_SOURCE_DIR}/../VortexEngine/include/vortex/world/level.h")
        get_filename_component(FETCHCONTENT_SOURCE_DIR_VORTEX "${PROJECT_SOURCE_DIR}/../VortexEngine" ABSOLUTE)
    endif()
    # The local revision may be unpublished. Require an explicit or sibling checkout.
    if(NOT EXISTS "${FETCHCONTENT_SOURCE_DIR_VORTEX}/include/vortex/world/level.h")
        message(FATAL_ERROR "ARCH-022 Vortex required. Set FETCHCONTENT_SOURCE_DIR_VORTEX to the canonical checkout.")
    endif()
    FetchContent_Declare(vortex
        GIT_REPOSITORY https://github.com/xXNukem/Vortex-Engine.git
        GIT_TAG 8187cc4ca2d693218f3295fef9828bfec593eb6f
    )
    FetchContent_MakeAvailable(vortex)
    if(VORTEX_ENABLE_FM AND NOT EXISTS "${vortex_SOURCE_DIR}/include/vortex/audio/fm.h")
        message(WARNING "This Vortex revision lacks FM. For music use -DFETCHCONTENT_SOURCE_DIR_VORTEX=/path/to/VortexEngine with IM-029B.")
    endif()
    foreach(header world/level.h core/graphics/indexed_lighting.h core/graphics/indexed_radiance.h core/graphics/indexed_runs.h
            core/graphics/indexed_page.h core/graphics/overlay_frame.h core/timeline.h world/player_motion.h render/first_person/sprites/actor_poses.h
            render/first_person/sprites/indexed_actors.h render/first_person/indexed_grid.h
            gpu/indexed_grid_scene.h)
        if(NOT EXISTS "${vortex_SOURCE_DIR}/include/vortex/${header}")
            message(FATAL_ERROR "ARCH-022 requires Vortex with ${header}. Configure -DFETCHCONTENT_SOURCE_DIR_VORTEX=/path/to/VortexEngine.")
        endif()
    endforeach()
endfunction()
woe_add_vortex()
