# Use the mark shipped by the selected Vortex revision. Embed its original
# PNG so a packaged application never needs the engine source tree at run time.
FetchContent_GetProperties(vortex SOURCE_DIR woe_engine_root)
set(woe_logo "${woe_engine_root}/docs/images/vortex-engine-logo.png")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${woe_logo}")
file(READ "${woe_logo}" woe_png HEX)
string(REGEX REPLACE "(..)" "0x\\1," woe_png "${woe_png}")
string(REPEAT "0x..," 16 woe_row)
string(REGEX REPLACE "(${woe_row})" "\\1\n" woe_png "${woe_png}")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/woe_vortex_logo.h"
    CONTENT "constexpr unsigned char vortex_logo_png[] = {${woe_png}};\n")
unset(woe_png)

add_library(woe_author_intro STATIC src/app/author_intro.cpp src/app/author_art.cpp)
target_include_directories(woe_author_intro PUBLIC src PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(woe_author_intro PUBLIC woe_resources Vortex::InputSDL Vortex::PresentationSDL SDL3::SDL3)
