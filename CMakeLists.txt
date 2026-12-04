cmake_minimum_required(VERSION 3.21)
project(WrathOfEarthRE LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)
include(cmake/Vortex.cmake)
find_package(SDL3 CONFIG REQUIRED)

add_library(woe_resources STATIC
    src/resources/rsc_archive.cpp
    src/resources/level_stream.cpp
    src/resources/level.cpp
    src/resources/texture_library.cpp
    src/resources/normal_palette.cpp)
target_include_directories(woe_resources PUBLIC src)

add_library(woe_scene STATIC src/integration/scene_frame.cpp)
target_include_directories(woe_scene PUBLIC src)
target_link_libraries(woe_scene PRIVATE Vortex::CPU)

add_executable(WrathOfEarthRE src/app/main.cpp)
target_link_libraries(WrathOfEarthRE PRIVATE woe_scene SDL3::SDL3)
if(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET WrathOfEarthRE POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:SDL3::SDL3-shared> $<TARGET_FILE_DIR:WrathOfEarthRE>
        VERBATIM)
endif()

if(BUILD_TESTING)
    add_executable(rsc_archive_test tests/rsc_archive.cpp)
    target_link_libraries(rsc_archive_test PRIVATE woe_resources)
    add_test(NAME rsc_archive COMMAND rsc_archive_test)

    set(rsc_original "${PROJECT_SOURCE_DIR}/original/WOE.RSC")
    add_executable(level_test tests/level.cpp)
    target_link_libraries(level_test PRIVATE woe_resources)
    add_test(NAME level_synthetic COMMAND level_test)

    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_executable(graphics_probe tests/graphics_probe.cpp)
    target_link_libraries(graphics_probe PRIVATE woe_resources)
    add_test(NAME graphics_synthetic COMMAND Python3::Interpreter -B
        "${PROJECT_SOURCE_DIR}/tests/graphics_synthetic.py" $<TARGET_FILE:graphics_probe>)

    set(woe_library "${PROJECT_SOURCE_DIR}/original/WOE.LIB")
    if(EXISTS "${rsc_original}" AND EXISTS "${woe_library}")
        set(sample_tools "${PROJECT_SOURCE_DIR}/research/levels")
        if(EXISTS "${PROJECT_SOURCE_DIR}/original/WOE.EXE" AND EXISTS "${sample_tools}/lib_samples.py")
            add_test(NAME graphics_reference COMMAND Python3::Interpreter -B
                "${PROJECT_SOURCE_DIR}/tests/graphics_reference.py" $<TARGET_FILE:graphics_probe>
                "${sample_tools}")
        endif()
        add_executable(level_probe tests/level_probe.cpp)
        target_link_libraries(level_probe PRIVATE woe_resources)
        add_test(NAME level_reference COMMAND Python3::Interpreter -B
            "${PROJECT_SOURCE_DIR}/tests/level_reference.py" $<TARGET_FILE:level_probe>
            "${rsc_original}" "${woe_library}")
    endif()
    set(rsc_manifest "${PROJECT_SOURCE_DIR}/research/extracted/rsc_extracted/manifest.json")
    if(EXISTS "${rsc_original}" AND EXISTS "${rsc_manifest}")
        add_executable(rsc_probe tests/rsc_probe.cpp)
        target_link_libraries(rsc_probe PRIVATE woe_resources)
        add_test(NAME rsc_manifest COMMAND Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/rsc_manifest.py" $<TARGET_FILE:rsc_probe>
            "${rsc_original}" "${rsc_manifest}")
    endif()

    add_executable(scene_frame_test tests/scene_frame.cpp)
    target_link_libraries(scene_frame_test PRIVATE woe_scene)
    add_test(NAME scene_frame COMMAND scene_frame_test)
    add_test(NAME app_smoke COMMAND WrathOfEarthRE --smoke-test)
    set_tests_properties(app_smoke PROPERTIES
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_RENDER_DRIVER=software"
        TIMEOUT 10)
endif()
