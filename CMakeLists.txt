cmake_minimum_required(VERSION 3.21)
project(WrathOfEarthRE VERSION 0.5.0 LANGUAGES CXX)
option(WOE_RELEASE_DISTRIBUTION "Prepare public distribution packages" OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)
include(cmake/Vortex.cmake)
find_package(SDL3 3.4 CONFIG REQUIRED)

add_library(woe_resources STATIC
    src/localization/art.cpp
    src/localization/catalog.cpp
    src/localization/captions.cpp
    src/localization/interface.cpp
    src/resources/menu_art.cpp
    src/resources/defeat_page.cpp
    src/resources/campaign_strip.cpp
    src/resources/rsc_archive.cpp
    src/resources/sound_bank.cpp
    src/resources/music.cpp
    src/resources/combat_lighting.cpp
    src/resources/shade_tables.cpp
    src/resources/game_random.cpp
    src/resources/hud_bank.cpp
    src/resources/hud_resources.cpp
    src/resources/hud_screen.cpp
    src/resources/panorama.cpp
    src/resources/projection_tables.cpp
    src/resources/plane_tables.cpp
    src/resources/item_catalog.cpp
    src/resources/projectile_catalog.cpp
    src/resources/weapon_catalog.cpp
    src/resources/actor_catalog.cpp
    src/resources/instances.cpp
    src/resources/sprites.cpp
    src/resources/level_data.cpp
    src/resources/level_stream.cpp
    src/resources/texture_library.cpp
    src/resources/normal_palette.cpp)
target_include_directories(woe_resources PUBLIC src)
if(MSVC)
    # The translation catalogue and game-specific font adapters use UTF-8 literals.
    target_compile_options(woe_resources PUBLIC /utf-8)
endif()
target_link_libraries(woe_resources PUBLIC Vortex::Core Vortex::Audio)

add_library(woe_world STATIC src/world/trial.cpp src/world/combat_lights.cpp src/world/projectiles.cpp src/world/actor_motion.cpp src/world/actor_decision.cpp src/world/level.cpp src/world/doors.cpp src/world/level_script.cpp)
target_link_libraries(woe_world PUBLIC woe_resources Vortex::Core)

add_library(woe_camera STATIC src/geometry/camera.cpp src/geometry/viewport.cpp)
target_link_libraries(woe_camera PUBLIC woe_world Vortex::CPU)

add_library(woe_player STATIC src/player/projectiles.cpp src/player/sonar.cpp src/player/player_state.cpp src/player/weapon_state.cpp src/player/player_motion.cpp src/player/collision.cpp src/app/hud_session.cpp src/app/campaign_presentation.cpp)
target_link_libraries(woe_player PUBLIC woe_camera PRIVATE Vortex::Core)

add_library(woe_scene STATIC
    src/render/lighting/catalog.cpp
    src/render/lighting/environment.cpp
    src/render/lighting/scene.cpp
    src/render/lighting/profile.cpp
    src/app/video_settings.cpp
    src/render/panels/level_panels.cpp
    src/render/sprites/level_sprites.cpp
    src/render/sprites/sprite_raster.cpp
    src/render/sprites/sprite_preparation.cpp
    src/render/level_assets.cpp
    src/render/hud_instruments.cpp
    src/render/helmet_art.cpp
    src/render/first_person_weapon.cpp
    src/render/helmet.cpp
    src/render/level_renderer.cpp
    src/render/walls/primary_walls.cpp
    src/render/planes/horizontal_planes.cpp
    src/render/grid_resources.cpp)
target_include_directories(woe_scene PUBLIC src)
target_link_libraries(woe_scene PUBLIC Vortex::CPU woe_player)

if(TARGET Vortex::GPU)
    target_sources(woe_scene PRIVATE src/integration/gpu_scene.cpp)
    target_link_libraries(woe_scene PUBLIC Vortex::GPU)
    target_compile_definitions(woe_scene PUBLIC WOE_GPU)
endif()

include(cmake/AuthorIntro.cmake)
set(woe_menu_sources src/app/diagnostics.cpp src/app/video.cpp src/app/menu.cpp src/app/preferences.cpp
    src/app/demo.cpp src/app/save_slot.cpp src/app/play_input.cpp src/app/game_audio.cpp)
set(woe_app_libraries woe_scene Vortex::AudioSDL Vortex::PresentationSDL Vortex::InputSDL SDL3::SDL3)
vortex_add_level_provider(woe_source src/integration/level_source.cpp woe_scene)
target_compile_definitions(woe_source PRIVATE VORTEX_GAME_EXECUTABLE="$<TARGET_FILE:WrathOfEarthRE>")
vortex_export_level_provider(woe_source "Wrath of Earth" DIRECTORY
    woe_scene woe_player woe_camera woe_world woe_resources Vortex::CPU Vortex::Audio)
vortex_add_level_inspector(woe_levels woe_source)

add_executable(WrathOfEarthRE src/app/main.cpp src/app/video_profile.cpp src/app/original_files.cpp src/app/launch.cpp
    src/app/campaign.cpp ${woe_menu_sources})
target_link_libraries(WrathOfEarthRE PRIVATE woe_author_intro ${woe_app_libraries})
find_package(Git QUIET)
if(Git_FOUND AND EXISTS "${PROJECT_SOURCE_DIR}/.git")
    execute_process(COMMAND "${GIT_EXECUTABLE}" describe --tags --always --dirty
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" OUTPUT_VARIABLE woe_revision OUTPUT_STRIP_TRAILING_WHITESPACE)
endif()
set_source_files_properties(src/app/diagnostics.cpp PROPERTIES
    COMPILE_DEFINITIONS "WOE_VERSION=\"${PROJECT_VERSION} ${woe_revision}\"")
if(WIN32)
    set_property(SOURCE src/app/diagnostics.cpp APPEND PROPERTY COMPILE_DEFINITIONS
        "WOE_CONFIGURATION=\"$<CONFIG>\"")
endif()
# A Windows cross-build cannot use the build host's source path as a DOS data directory.
if(NOT WOE_RELEASE_DISTRIBUTION AND NOT (WIN32 AND CMAKE_CROSSCOMPILING))
    target_compile_definitions(WrathOfEarthRE PRIVATE WOE_DEVELOPMENT_ORIGINAL="${PROJECT_SOURCE_DIR}/original")
endif()
if(APPLE AND NOT WOE_RELEASE_DISTRIBUTION)
    # Keep the development CLI target and a sibling bundle for Finder.
    configure_file("${PROJECT_SOURCE_DIR}/cmake/Info.plist"
                   "${CMAKE_CURRENT_BINARY_DIR}/WoeInfo.plist" @ONLY)
    set(woe_bundle "$<TARGET_FILE_DIR:WrathOfEarthRE>/WrathOfEarthRE.app/Contents")
    add_custom_command(TARGET WrathOfEarthRE POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${woe_bundle}/MacOS" "${woe_bundle}/Resources"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_BINARY_DIR}/WoeInfo.plist" "${woe_bundle}/Info.plist"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:WrathOfEarthRE>" "${woe_bundle}/MacOS/WrathOfEarthRE"
        VERBATIM)
elseif(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET WrathOfEarthRE POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:SDL3::SDL3-shared> $<TARGET_FILE_DIR:WrathOfEarthRE>
        VERBATIM)
endif()

if(BUILD_TESTING)
    add_executable(woe_lighting EXCLUDE_FROM_ALL tools/lighting.cpp)
    target_link_libraries(woe_lighting PRIVATE woe_scene)
    add_executable(original_files_test tests/original_files.cpp src/app/original_files.cpp)
    target_link_libraries(original_files_test PRIVATE woe_resources SDL3::SDL3)
    add_test(NAME original_files COMMAND original_files_test)
    if(TARGET Vortex::GPU)
        add_executable(lighting_benchmark EXCLUDE_FROM_ALL tests/lighting_benchmark.cpp src/app/play_input.cpp)
        target_link_libraries(lighting_benchmark PRIVATE woe_scene Vortex::InputSDL SDL3::SDL3)
        add_executable(video_benchmark EXCLUDE_FROM_ALL tests/video_benchmark.cpp
            src/app/video.cpp src/app/play_input.cpp)
        if(WIN32)
            target_link_libraries(video_benchmark PRIVATE pdh)
        endif()
        target_link_libraries(video_benchmark PRIVATE woe_scene Vortex::InputSDL Vortex::PresentationSDL SDL3::SDL3)
    endif()

    add_executable(rsc_archive_test tests/rsc_archive.cpp)
    target_link_libraries(rsc_archive_test PRIVATE woe_resources)
    add_test(NAME rsc_archive COMMAND rsc_archive_test)

    set(rsc_original "${PROJECT_SOURCE_DIR}/original/WOE.RSC")
    add_executable(shade_tables_test tests/shade_tables.cpp)
    target_link_libraries(shade_tables_test PRIVATE woe_resources)
    add_test(NAME shade_tables_limits COMMAND shade_tables_test)
    if(EXISTS "${rsc_original}")
        add_executable(sprite_raster_test tests/sprite_raster.cpp)
        target_link_libraries(sprite_raster_test PRIVATE woe_scene)
        add_test(NAME sprite_raster COMMAND sprite_raster_test "${rsc_original}")
        add_executable(sprite_preparation_test tests/sprite_preparation.cpp)
        target_link_libraries(sprite_preparation_test PRIVATE woe_scene)
        add_test(NAME sprite_preparation COMMAND sprite_preparation_test "${rsc_original}")
        add_test(NAME shade_tables_reference COMMAND shade_tables_test "${rsc_original}")
    endif()
    add_executable(level_test tests/level.cpp)
    target_link_libraries(level_test PRIVATE woe_world)
    add_test(NAME level_synthetic COMMAND level_test)

    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME localization_audit COMMAND Python3::Interpreter -B
        "${PROJECT_SOURCE_DIR}/tests/localization_audit.py")
    add_executable(inventory_test tests/inventory.cpp)
    target_link_libraries(inventory_test PRIVATE woe_resources)
    add_test(NAME inventory_slots COMMAND inventory_test)
    if(EXISTS "${rsc_original}" AND EXISTS "${PROJECT_SOURCE_DIR}/original/WOE.EXE")
        add_test(NAME inventory_resources COMMAND inventory_test "${PROJECT_SOURCE_DIR}/original")
    endif()
    add_executable(hud_resources_test tests/hud_resources.cpp)
    target_link_libraries(hud_resources_test PRIVATE woe_resources)
    add_test(NAME hud_bank_synthetic COMMAND Python3::Interpreter -B
        "${PROJECT_SOURCE_DIR}/tests/hud_bank_synthetic.py" $<TARGET_FILE:hud_resources_test>)
    if(EXISTS "${rsc_original}" AND EXISTS "${PROJECT_SOURCE_DIR}/original/WOE.EXE")
        add_executable(music_test tests/music.cpp)
        target_link_libraries(music_test PRIVATE woe_resources)
        add_test(NAME music_dos COMMAND Python3::Interpreter -B "${PROJECT_SOURCE_DIR}/tests/music.py"
            $<TARGET_FILE:music_test> "${PROJECT_SOURCE_DIR}")

        add_executable(game_audio_test tests/game_audio.cpp src/app/game_audio.cpp)
        target_link_libraries(game_audio_test PRIVATE woe_resources Vortex::AudioSDL)
        set(audio_capture_dir "${PROJECT_SOURCE_DIR}/research/validation/im028a")
        set(audio_capture_args "")
        if(EXISTS "${audio_capture_dir}/first.dma")
            set(audio_capture_args "${audio_capture_dir}")
        endif()
        add_test(NAME audio_mix_dos COMMAND game_audio_test "${PROJECT_SOURCE_DIR}/original" mix ${audio_capture_args})
        add_test(NAME audio_device_sdl COMMAND game_audio_test "${PROJECT_SOURCE_DIR}/original" device)

        add_executable(weapon_state_test tests/weapon_state.cpp)
        target_link_libraries(weapon_state_test PRIVATE woe_player)
        add_test(NAME weapon_state_dos COMMAND weapon_state_test "${PROJECT_SOURCE_DIR}/original")
        add_executable(player_state_test tests/player_state.cpp)
        target_link_libraries(player_state_test PRIVATE woe_player)
        add_test(NAME player_state_dos COMMAND player_state_test "${PROJECT_SOURCE_DIR}/original/WOE.EXE")
        if(EXISTS "${PROJECT_SOURCE_DIR}/original/WOE.LIB")
            add_executable(audio_events_test tests/audio_events.cpp src/app/play_input.cpp src/app/game_audio.cpp)
            target_link_libraries(audio_events_test PRIVATE woe_scene Vortex::InputSDL Vortex::AudioSDL)
            add_test(NAME audio_events_dos COMMAND audio_events_test "${PROJECT_SOURCE_DIR}/original")
            add_executable(combat_damage_test tests/combat_damage.cpp)
            target_link_libraries(combat_damage_test PRIVATE woe_player)
            add_test(NAME combat_damage_dos COMMAND combat_damage_test "${PROJECT_SOURCE_DIR}/original")
            add_executable(actor_motion_test tests/actor_motion.cpp)
            target_link_libraries(actor_motion_test PRIVATE woe_world)
            add_test(NAME actor_motion_dos COMMAND actor_motion_test "${PROJECT_SOURCE_DIR}/original")
            add_executable(actor_decision_test tests/actor_decision.cpp)
            target_link_libraries(actor_decision_test PRIVATE woe_world)
            add_test(NAME actor_decisions_dos COMMAND actor_decision_test "${PROJECT_SOURCE_DIR}/original")
            add_executable(actor_catalog_test tests/actor_catalog.cpp)
            target_link_libraries(actor_catalog_test PRIVATE woe_world)
            add_test(NAME actor_catalog COMMAND actor_catalog_test "${PROJECT_SOURCE_DIR}/original")
            add_executable(weapon_hud_test tests/weapon_hud.cpp src/app/play_input.cpp)
            target_link_libraries(weapon_hud_test PRIVATE woe_scene Vortex::InputSDL)
            add_test(NAME weapon_hud_cpu_dos COMMAND weapon_hud_test "${PROJECT_SOURCE_DIR}/original" cpu)
            if(APPLE AND TARGET Vortex::GPU)
                add_test(NAME weapon_hud_metal_dos COMMAND weapon_hud_test "${PROJECT_SOURCE_DIR}/original" metal)
            endif()
            add_executable(infrared_test tests/infrared.cpp)
            target_link_libraries(infrared_test PRIVATE woe_scene)
            add_test(NAME infrared_cpu_dos COMMAND infrared_test "${PROJECT_SOURCE_DIR}/original" cpu)
            if(APPLE AND TARGET Vortex::GPU)
                add_test(NAME infrared_metal COMMAND infrared_test "${PROJECT_SOURCE_DIR}/original" metal)
            endif()
            add_executable(combat_lighting_test tests/combat_lighting.cpp src/app/play_input.cpp)
            target_link_libraries(combat_lighting_test PRIVATE woe_scene Vortex::InputSDL)
            add_test(NAME combat_lighting_cpu_dos COMMAND combat_lighting_test "${PROJECT_SOURCE_DIR}/original" cpu)
            add_executable(projectiles_test tests/projectiles.cpp src/app/play_input.cpp)
            target_link_libraries(projectiles_test PRIVATE woe_scene Vortex::InputSDL)
            add_test(NAME projectiles_cpu_dos COMMAND projectiles_test "${PROJECT_SOURCE_DIR}/original" cpu)
            if(APPLE AND TARGET Vortex::GPU)
                add_test(NAME combat_lighting_metal COMMAND combat_lighting_test "${PROJECT_SOURCE_DIR}/original" metal)
                add_test(NAME projectiles_metal COMMAND projectiles_test "${PROJECT_SOURCE_DIR}/original" metal)
            endif()
            add_executable(first_person_weapon_test tests/first_person_weapon.cpp src/app/play_input.cpp)
            target_link_libraries(first_person_weapon_test PRIVATE woe_scene Vortex::InputSDL)
            add_test(NAME first_person_weapon_cpu_dos COMMAND first_person_weapon_test "${PROJECT_SOURCE_DIR}/original" cpu)
            if(APPLE AND TARGET Vortex::GPU)
                add_test(NAME first_person_weapon_metal_dos COMMAND first_person_weapon_test "${PROJECT_SOURCE_DIR}/original" metal)
            endif()
            add_executable(inventory_access_test tests/inventory_access.cpp src/app/play_input.cpp)
            target_link_libraries(inventory_access_test PRIVATE woe_scene Vortex::InputSDL)
            add_test(NAME inventory_access_dos COMMAND inventory_access_test "${PROJECT_SOURCE_DIR}/original")
            add_executable(item_actions_test tests/item_actions.cpp src/app/play_input.cpp)
            target_link_libraries(item_actions_test PRIVATE woe_scene Vortex::InputSDL)
            add_test(NAME item_actions_dos COMMAND item_actions_test "${PROJECT_SOURCE_DIR}/original")
            if(TARGET Vortex::GPU)
                if(APPLE)
                    add_test(NAME item_actions_metal COMMAND item_actions_test "${PROJECT_SOURCE_DIR}/original" --metal)
                else()
                    add_test(NAME item_actions_gpu COMMAND item_actions_test "${PROJECT_SOURCE_DIR}/original" --gpu)
                endif()
            endif()
            set(inventory_evidence "${PROJECT_SOURCE_DIR}/research/validation/im022d")
            if(EXISTS "${inventory_evidence}/use/captures/woe_005.raw1.png")
                add_executable(inventory_hud_test tests/inventory_hud.cpp src/app/play_input.cpp)
                target_link_libraries(inventory_hud_test PRIVATE woe_scene Vortex::InputSDL)
                foreach(backend cpu metal)
                    if(backend STREQUAL "cpu" OR TARGET Vortex::GPU)
                        add_test(NAME inventory_hud_${backend}_dos COMMAND Python3::Interpreter -B
                            "${PROJECT_SOURCE_DIR}/tests/inventory_hud_dos.py" $<TARGET_FILE:hud_instruments_test>
                            $<TARGET_FILE:inventory_hud_test> "${PROJECT_SOURCE_DIR}/original" "${inventory_evidence}" ${backend})
                    endif()
                endforeach()
            endif()
            add_executable(level_progression_test tests/level_progression.cpp src/app/play_input.cpp)
            target_link_libraries(level_progression_test PRIVATE woe_scene Vortex::InputSDL)
            add_executable(cell_animation_test tests/cell_animation.cpp)
            target_link_libraries(cell_animation_test PRIVATE woe_scene)
            add_test(NAME cell_animation_dos COMMAND cell_animation_test "${PROJECT_SOURCE_DIR}/original")
            add_executable(video_runtime_test tests/video_runtime.cpp src/app/video_profile.cpp ${woe_menu_sources})
            target_link_libraries(video_runtime_test PRIVATE ${woe_app_libraries})
            add_test(NAME video_runtime COMMAND video_runtime_test "${PROJECT_SOURCE_DIR}/original"
                "${PROJECT_BINARY_DIR}/video-runtime" dummy)
            set_tests_properties(video_runtime PROPERTIES
                ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_RENDER_DRIVER=software" TIMEOUT 20)
            if(WIN32 AND TARGET Vortex::GPU)
                set_property(TEST video_runtime APPEND PROPERTY ENVIRONMENT "SDL_GPU_DRIVER=unavailable-test-driver")
                add_test(NAME video_runtime_windows_gpu COMMAND video_runtime_test "${PROJECT_SOURCE_DIR}/original"
                    "${PROJECT_BINARY_DIR}/video-windows-gpu" native)
                set_tests_properties(video_runtime_windows_gpu PROPERTIES RUN_SERIAL TRUE TIMEOUT 60 LABELS GPU)
            endif()
            if(APPLE AND TARGET Vortex::GPU)
                add_test(NAME video_runtime_metal COMMAND video_runtime_test "${PROJECT_SOURCE_DIR}/original"
                    "${PROJECT_BINARY_DIR}/video-metal" native)
                set_tests_properties(video_runtime_metal PROPERTIES
                    ENVIRONMENT "SDL_GPU_DRIVER=metal" RUN_SERIAL TRUE TIMEOUT 45)
            endif()
            add_executable(lighting_sequence_test tests/lighting_sequence.cpp src/app/play_input.cpp)
            target_link_libraries(lighting_sequence_test PRIVATE woe_scene Vortex::InputSDL)
            add_test(NAME lighting_sequence COMMAND lighting_sequence_test "${PROJECT_SOURCE_DIR}/original" cpu)
            if(TARGET Vortex::GPU AND (APPLE OR WIN32))
                add_test(NAME lighting_sequence_gpu COMMAND lighting_sequence_test "${PROJECT_SOURCE_DIR}/original" gpu)
            endif()
            add_executable(lighting_profile_test tests/lighting_profile.cpp src/app/launch.cpp)
            vortex_bind_level_providers(lighting_profile_test woe_source)
            target_link_libraries(lighting_profile_test PRIVATE woe_scene Vortex::InputSDL)
            add_test(NAME lighting_profile COMMAND lighting_profile_test "${PROJECT_SOURCE_DIR}/original")
            add_executable(dynamic_lighting_test tests/dynamic_lighting.cpp src/app/launch.cpp)
            target_link_libraries(dynamic_lighting_test PRIVATE woe_scene Vortex::InputSDL)
            add_test(NAME dynamic_lighting COMMAND dynamic_lighting_test "${PROJECT_SOURCE_DIR}/original")
            if(TARGET Vortex::GPU AND (APPLE OR WIN32))
                add_test(NAME dynamic_lighting_gpu COMMAND dynamic_lighting_test "${PROJECT_SOURCE_DIR}/original" --gpu)
            endif()
            add_executable(modern_video_test tests/modern_video.cpp src/app/play_input.cpp)
            target_link_libraries(modern_video_test PRIVATE woe_scene Vortex::InputSDL)
            add_test(NAME modern_video COMMAND modern_video_test "${PROJECT_SOURCE_DIR}/original")
            add_executable(level_transition_lifetime_test tests/level_transition_lifetime.cpp src/app/play_input.cpp)
            target_link_libraries(level_transition_lifetime_test PRIVATE woe_scene Vortex::InputSDL)
            add_executable(campaign_endings_test tests/campaign_endings.cpp src/app/play_input.cpp)
            target_link_libraries(campaign_endings_test PRIVATE woe_scene Vortex::InputSDL)
            add_test(NAME campaign_endings COMMAND campaign_endings_test "${PROJECT_SOURCE_DIR}/original")
            add_test(NAME level_transition_lifetime COMMAND level_transition_lifetime_test "${PROJECT_SOURCE_DIR}/original")
            if(APPLE AND TARGET Vortex::GPU)
                add_test(NAME campaign_endings_metal COMMAND campaign_endings_test "${PROJECT_SOURCE_DIR}/original" --metal)
                add_test(NAME cell_animation_metal COMMAND cell_animation_test "${PROJECT_SOURCE_DIR}/original" --metal)
                add_test(NAME modern_video_metal COMMAND modern_video_test "${PROJECT_SOURCE_DIR}/original" --metal)
                add_test(NAME level_transition_lifetime_metal COMMAND level_transition_lifetime_test "${PROJECT_SOURCE_DIR}/original" --metal)
            endif()
            set(scanout_refs "${PROJECT_SOURCE_DIR}/research/validation")
            set(scanout_backends cpu)
            if(APPLE AND TARGET Vortex::GPU)
                list(APPEND scanout_backends metal)
            endif()
            foreach(backend IN LISTS scanout_backends)
                if(EXISTS "${scanout_refs}/im021d2/captures/woe_009.raw1.png")
                    add_test(NAME defeat_scanout_${backend} COMMAND Python3::Interpreter -B
                        "${PROJECT_SOURCE_DIR}/tests/dos_scanout.py" defeat ${backend} $<TARGET_FILE:campaign_endings_test>
                        "${scanout_refs}" "${PROJECT_SOURCE_DIR}/original")
                endif()
                if(EXISTS "${scanout_refs}/im011/presentation/captures/woe_007.raw1.png" AND
                   EXISTS "${scanout_refs}/im011/north25-dos.png" AND EXISTS "${scanout_refs}/im011/north79-dos.png"
                   AND EXISTS "${scanout_refs}/im011/initial-dos.png")
                    add_test(NAME sky_scanout_${backend} COMMAND Python3::Interpreter -B
                        "${PROJECT_SOURCE_DIR}/tests/dos_scanout.py" sky ${backend} $<TARGET_FILE:WrathOfEarthRE>
                        "${scanout_refs}" "${PROJECT_SOURCE_DIR}/original")
                    set_tests_properties(sky_scanout_${backend} PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
                endif()
            endforeach()
            add_test(NAME level_progression_dos COMMAND level_progression_test "${PROJECT_SOURCE_DIR}/original")
        endif()
        add_executable(hud_session_test tests/hud_session.cpp src/app/play_input.cpp)
        target_link_libraries(hud_session_test PRIVATE woe_scene Vortex::InputSDL)
        add_test(NAME hud_script_session COMMAND hud_session_test "${PROJECT_SOURCE_DIR}/original")
        add_executable(hud_instruments_test tests/hud_instruments.cpp)
        target_link_libraries(hud_instruments_test PRIVATE woe_scene)
        add_test(NAME hud_systems_dos COMMAND hud_instruments_test "${PROJECT_SOURCE_DIR}/original" systems)
        add_test(NAME hud_faults_dos COMMAND hud_instruments_test "${PROJECT_SOURCE_DIR}/original" faults)
        add_test(NAME hud_instrument_updates COMMAND hud_instruments_test "${PROJECT_SOURCE_DIR}/original" transition)
        add_test(NAME hud_instrument_bounds COMMAND hud_instruments_test "${PROJECT_SOURCE_DIR}/original" bounds)
        add_test(NAME hud_resources COMMAND hud_resources_test "${PROJECT_SOURCE_DIR}/original")
        set(hud_captures "${PROJECT_SOURCE_DIR}/research/validation/im019a/captures")
        if(EXISTS "${hud_captures}/woe_008.raw1.png" AND EXISTS "${hud_captures}/woe_009.raw1.png"
           AND EXISTS "${hud_captures}/woe_011.raw1.png")
            set(helmet_backends cpu)
            if(TARGET Vortex::GPU)
                list(APPEND helmet_backends gpu)
            endif()
            foreach(backend IN LISTS helmet_backends)
                set(briefing_refs "${PROJECT_SOURCE_DIR}/research/validation/im019e/references")
                if(EXISTS "${briefing_refs}/briefing-1.png" AND EXISTS "${briefing_refs}/briefing-2.png")
                    add_test(NAME briefing_${backend}_dos COMMAND Python3::Interpreter -B
                        "${PROJECT_SOURCE_DIR}/tests/hud_briefing_dos.py" $<TARGET_FILE:WrathOfEarthRE>
                        $<TARGET_FILE:hud_session_test> "${PROJECT_SOURCE_DIR}/original"
                        "${PROJECT_SOURCE_DIR}/research/validation" ${backend})
                    set_tests_properties(briefing_${backend}_dos PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
                endif()
                add_test(NAME helmet_${backend}_reference COMMAND Python3::Interpreter -B
                    "${PROJECT_SOURCE_DIR}/tests/helmet_reference.py" $<TARGET_FILE:WrathOfEarthRE>
                    "${PROJECT_SOURCE_DIR}/original" ${backend} "${hud_captures}" $<TARGET_FILE:hud_instruments_test>)
                set_tests_properties(helmet_${backend}_reference PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
            endforeach()
            set(hud_validation "${PROJECT_SOURCE_DIR}/research/validation")
            if(EXISTS "${hud_validation}/im019d/map.gs" AND EXISTS "${hud_validation}/im019d/entrance/entrance.gs"
               AND EXISTS "${hud_validation}/im019d/captures/woe_003.raw1.png")
                add_test(NAME hud_instrument_dos COMMAND Python3::Interpreter -B
                    "${PROJECT_SOURCE_DIR}/tests/hud_instrument_captures.py" $<TARGET_FILE:hud_instruments_test>
                    "${PROJECT_SOURCE_DIR}/original" "${hud_validation}")
            endif()
            add_test(NAME hud_dos_captures COMMAND Python3::Interpreter -B
                "${PROJECT_SOURCE_DIR}/tests/hud_captures.py" $<TARGET_FILE:hud_resources_test>
                "${PROJECT_SOURCE_DIR}/original" "${hud_captures}")
        endif()
    endif()

    add_executable(graphics_probe tests/graphics_probe.cpp)
    target_link_libraries(graphics_probe PRIVATE woe_world)
    add_test(NAME graphics_synthetic COMMAND Python3::Interpreter -B
        "${PROJECT_SOURCE_DIR}/tests/graphics_synthetic.py" $<TARGET_FILE:graphics_probe>)

    add_executable(player_motion_test tests/player_motion.cpp)
    target_link_libraries(player_motion_test PRIVATE woe_player)
    add_test(NAME player_motion_time COMMAND player_motion_test time)

    add_executable(camera_probe tests/camera_probe.cpp)
    target_link_libraries(camera_probe PRIVATE woe_camera)
    add_test(NAME camera_synthetic COMMAND Python3::Interpreter -B
        "${PROJECT_SOURCE_DIR}/tests/camera_reference.py" $<TARGET_FILE:camera_probe>)
    set(woe_library "${PROJECT_SOURCE_DIR}/original/WOE.LIB")
    if(EXISTS "${rsc_original}" AND EXISTS "${woe_library}")
        add_executable(instances_test tests/instances.cpp)
        target_link_libraries(instances_test PRIVATE woe_world)
        add_test(NAME instances_000 COMMAND instances_test "${rsc_original}" "${woe_library}")
        add_executable(sprite_probe tests/sprite_probe.cpp)
        target_link_libraries(sprite_probe PRIVATE woe_world)
        add_test(NAME sprites_000 COMMAND Python3::Interpreter -B
            "${PROJECT_SOURCE_DIR}/tests/sprites_000.py" $<TARGET_FILE:sprite_probe> "${rsc_original}" "${woe_library}")
        if(EXISTS "${PROJECT_SOURCE_DIR}/original/WOE.EXE")
            add_executable(sonar_test tests/sonar.cpp)
            target_link_libraries(sonar_test PRIVATE woe_scene)
            add_test(NAME sonar_dos COMMAND sonar_test "${PROJECT_SOURCE_DIR}/original")
            add_executable(player_special_motion_test tests/player_special_motion.cpp src/app/play_input.cpp)
            target_link_libraries(player_special_motion_test PRIVATE woe_player Vortex::InputSDL)
            add_test(NAME player_special_motion COMMAND player_special_motion_test "${PROJECT_SOURCE_DIR}/original")
        endif()
        add_executable(script_actions_test tests/script_actions.cpp src/app/play_input.cpp)
        target_link_libraries(script_actions_test PRIVATE woe_scene Vortex::InputSDL)
        add_test(NAME script_actions COMMAND script_actions_test "${PROJECT_SOURCE_DIR}/original")
        if(APPLE AND TARGET Vortex::GPU)
            add_test(NAME script_actions_metal COMMAND script_actions_test "${PROJECT_SOURCE_DIR}/original" metal)
        endif()
        add_executable(author_intro_test tests/author_intro.cpp)
        target_link_libraries(author_intro_test PRIVATE woe_author_intro)
        add_test(NAME author_intro COMMAND author_intro_test "${PROJECT_SOURCE_DIR}/original")
        if(APPLE AND TARGET Vortex::GPU)
            add_test(NAME author_intro_metal COMMAND author_intro_test "${PROJECT_SOURCE_DIR}/original" "" metal)
        endif()
        add_executable(localization_test tests/localization.cpp src/app/preferences.cpp src/app/game_audio.cpp
            src/app/demo.cpp src/app/play_input.cpp)
        target_link_libraries(localization_test PRIVATE woe_scene Vortex::InputSDL Vortex::AudioSDL)
        add_test(NAME localization COMMAND localization_test "${PROJECT_SOURCE_DIR}/original")
        add_executable(front_end_test tests/front_end.cpp src/app/preferences.cpp src/app/save_slot.cpp
            src/app/campaign.cpp src/app/play_input.cpp)
        target_link_libraries(front_end_test PRIVATE woe_scene Vortex::InputSDL)
        add_test(NAME front_end COMMAND front_end_test "${PROJECT_SOURCE_DIR}/original")
        add_executable(campaign_flow_test tests/campaign_flow.cpp src/app/campaign.cpp src/app/play_input.cpp)
        target_link_libraries(campaign_flow_test PRIVATE woe_scene Vortex::InputSDL)
        add_test(NAME campaign_flow COMMAND campaign_flow_test "${PROJECT_SOURCE_DIR}/original")
        add_executable(context_test tests/context.cpp src/app/play_input.cpp)
        target_link_libraries(context_test PRIVATE woe_scene Vortex::InputSDL)
        add_test(NAME context COMMAND context_test "${PROJECT_SOURCE_DIR}/original")
        add_executable(bindings_test tests/bindings.cpp src/app/play_input.cpp)
        target_link_libraries(bindings_test PRIVATE woe_player Vortex::InputSDL)
        add_test(NAME bindings COMMAND bindings_test "${PROJECT_SOURCE_DIR}/original")
        add_executable(save_slot_test tests/save_slot.cpp src/app/save_slot.cpp)
        target_include_directories(save_slot_test PRIVATE src)
        target_link_libraries(save_slot_test PRIVATE Vortex::InputSDL)
        add_test(NAME save_slot COMMAND save_slot_test)
        add_executable(demo_test tests/demo.cpp src/app/demo.cpp src/app/play_input.cpp)
        target_link_libraries(demo_test PRIVATE woe_scene Vortex::InputSDL)
        add_test(NAME demo COMMAND demo_test "${PROJECT_SOURCE_DIR}/original")
        add_executable(play_input_test tests/play_input.cpp src/app/play_input.cpp)
        target_link_libraries(play_input_test PRIVATE woe_player Vortex::InputSDL)
        add_test(NAME play_input COMMAND play_input_test "${PROJECT_SOURCE_DIR}/original")
        foreach(check IN ITEMS displacement rotation acceleration collision)
            add_test(NAME player_motion_${check} COMMAND player_motion_test ${check} "${PROJECT_SOURCE_DIR}/original")
        endforeach()
        add_test(NAME camera_reference COMMAND Python3::Interpreter -B
            "${PROJECT_SOURCE_DIR}/tests/camera_reference.py" $<TARGET_FILE:camera_probe>
            "${rsc_original}" "${woe_library}")
        set(sample_tools "${PROJECT_SOURCE_DIR}/research/levels")
        if(EXISTS "${PROJECT_SOURCE_DIR}/original/WOE.EXE" AND EXISTS "${sample_tools}/lib_samples.py")
            add_test(NAME graphics_reference COMMAND Python3::Interpreter -B
                "${PROJECT_SOURCE_DIR}/tests/graphics_reference.py" $<TARGET_FILE:graphics_probe>
                "${sample_tools}")
        endif()
        add_executable(level_probe tests/level_probe.cpp)
        target_link_libraries(level_probe PRIVATE woe_world)
        add_test(NAME level_reference COMMAND Python3::Interpreter -B
            "${PROJECT_SOURCE_DIR}/tests/level_reference.py" $<TARGET_FILE:level_probe>
            "${rsc_original}" "${woe_library}")
        # 2^32 must not silently select level zero on LP64 hosts.
        file(SIZE "${woe_library}" library_bytes)
        add_test(NAME level_probe_wide_number COMMAND level_probe "${rsc_original}" 4294967296 "${library_bytes}")
        set_tests_properties(level_probe_wide_number PROPERTIES WILL_FAIL TRUE)
    endif()
    set(rsc_manifest "${PROJECT_SOURCE_DIR}/research/extracted/rsc_extracted/manifest.json")
    if(EXISTS "${rsc_original}" AND EXISTS "${rsc_manifest}")
        add_executable(rsc_probe tests/rsc_probe.cpp)
        target_link_libraries(rsc_probe PRIVATE woe_resources)
        add_test(NAME rsc_manifest COMMAND Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/rsc_manifest.py" $<TARGET_FILE:rsc_probe>
            "${rsc_original}" "${rsc_manifest}")
    endif()

    add_executable(doors_test tests/doors.cpp src/app/play_input.cpp)
    target_link_libraries(doors_test PRIVATE woe_scene Vortex::InputSDL)
    add_test(NAME doors_synthetic COMMAND doors_test)
    if(EXISTS "${rsc_original}" AND EXISTS "${woe_library}" AND EXISTS "${PROJECT_SOURCE_DIR}/original/WOE.EXE")
        add_executable(wall_interaction_test tests/wall_interaction.cpp src/app/play_input.cpp)
        target_link_libraries(wall_interaction_test PRIVATE woe_scene Vortex::InputSDL)
        add_test(NAME wall_interaction_dos COMMAND wall_interaction_test "${PROJECT_SOURCE_DIR}/original")
        add_test(NAME doors_dos_50_51 COMMAND doors_test "${PROJECT_SOURCE_DIR}/original")
        add_test(NAME doors_dos_collision COMMAND doors_test "${PROJECT_SOURCE_DIR}/original" collision)
    endif()

    add_executable(primary_walls_test tests/primary_walls.cpp)
    target_link_libraries(primary_walls_test PRIVATE woe_scene)
    add_test(NAME primary_contacts COMMAND primary_walls_test)
    if(EXISTS "${rsc_original}" AND EXISTS "${woe_library}" AND EXISTS "${PROJECT_SOURCE_DIR}/original/WOE.EXE")
        add_executable(secondary_faces_test tests/secondary_faces.cpp)
        target_link_libraries(secondary_faces_test PRIVATE woe_scene)
        add_test(NAME secondary_faces COMMAND secondary_faces_test "${PROJECT_SOURCE_DIR}/original")
        add_executable(panels_test tests/panels.cpp)
        target_link_libraries(panels_test PRIVATE woe_scene)
        add_test(NAME panels_reference COMMAND panels_test "${PROJECT_SOURCE_DIR}/original")
        add_executable(panorama_test tests/panorama.cpp)
        target_link_libraries(panorama_test PRIVATE woe_scene)
        add_test(NAME panorama_reference COMMAND panorama_test "${PROJECT_SOURCE_DIR}/original")
        add_test(NAME primary_reference COMMAND primary_walls_test "${PROJECT_SOURCE_DIR}/original")
        if(TARGET Vortex::GPU)
            if(APPLE)
                add_test(NAME sprite_raster_metal COMMAND sprite_raster_test "${rsc_original}" --metal)
                set_tests_properties(sprite_raster_metal PROPERTIES ENVIRONMENT "SDL_GPU_DRIVER=metal")
            elseif(WIN32)
                foreach(driver direct3d12 vulkan)
                    add_test(NAME sprite_raster_${driver} COMMAND sprite_raster_test "${rsc_original}" --gpu)
                    set_tests_properties(sprite_raster_${driver} PROPERTIES ENVIRONMENT "SDL_GPU_DRIVER=${driver}" RUN_SERIAL TRUE)
                endforeach()
            endif()
            add_test(NAME gpu_level_reference COMMAND Python3::Interpreter
                "${PROJECT_SOURCE_DIR}/tests/gpu_level_reference.py" $<TARGET_FILE:WrathOfEarthRE>)
            set_tests_properties(gpu_level_reference PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        endif()
        add_test(NAME app_smoke COMMAND WrathOfEarthRE --smoke-test)
        set_tests_properties(app_smoke PROPERTIES
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
            ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
            TIMEOUT 10)
    endif()

    add_executable(scene_frame_test tests/scene_frame.cpp)
    target_link_libraries(scene_frame_test PRIVATE woe_scene)
    add_test(NAME scene_frame COMMAND scene_frame_test)

endif()

if(WOE_RELEASE_DISTRIBUTION)
    include(cmake/WoeReleaseDistribution.cmake)
endif()

if(BUILD_TESTING AND EXISTS "${PROJECT_SOURCE_DIR}/original/WOE.RSC" AND
   EXISTS "${PROJECT_SOURCE_DIR}/original/WOE.LIB" AND EXISTS "${PROJECT_SOURCE_DIR}/original/WOE.EXE")
    add_test(NAME woe_world COMMAND woe_levels "${PROJECT_SOURCE_DIR}/original" 0)
    set_tests_properties(woe_world PROPERTIES PASS_REGULAR_EXPRESSION
        "grid=128x128 channels=10.*boundaries=17833 portals=114 entities=1109 dynamics=297.*images=1388 texels=5648513")
    add_test(NAME woe_catalog COMMAND woe_levels "${PROJECT_SOURCE_DIR}/original" all)
    set_tests_properties(woe_catalog PROPERTIES FAIL_REGULAR_EXPRESSION
        "boundaries=0 |entities=0 |images=0 |texels=0 ")
endif()

vortex_record_product(WrathOfEarthRE Vortex::CPU Vortex::GPU
    Vortex::Audio Vortex::PresentationSDL Vortex::AudioSDL Vortex::InputSDL)
