include(FetchContent)
# Keep dependency test options local to this function.
function(woe_add_vortex)
    set(BUILD_TESTING OFF)
    set(VORTEX_ENABLE_SDL3 ON)
    FetchContent_Declare(vortex
        GIT_REPOSITORY https://github.com/xXNukem/Vortex-Engine.git
        GIT_TAG 814797fd66406c80bc830dd9a282bb9d29205ba7
    )
    FetchContent_MakeAvailable(vortex)
    foreach(header core/graphics/indexed_lighting.h core/graphics/indexed_runs.h
            core/graphics/indexed_page.h core/graphics/overlay_frame.h core/timeline.h world/player_motion.h render/first_person/sprites/actor_poses.h
            render/first_person/sprites/indexed_actors.h render/first_person/indexed_grid.h
            gpu/indexed_grid_scene.h)
        if(NOT EXISTS "${vortex_SOURCE_DIR}/include/vortex/${header}")
            message(FATAL_ERROR "ARCH-021 requires Vortex with ${header}. Configure -DFETCHCONTENT_SOURCE_DIR_VORTEX=/path/to/VortexEngine.")
        endif()
    endforeach()
endfunction()
woe_add_vortex()
