# Optional public distribution, kept separate from normal developer builds.
if(NOT TARGET WrathOfEarthRE)
    message(FATAL_ERROR "Release packaging requires WrathOfEarthRE")
endif()
set(_woe_icons "${PROJECT_SOURCE_DIR}/packaging/icons")
set_target_properties(WrathOfEarthRE PROPERTIES OUTPUT_NAME WrathOfEarthRE)
if(APPLE)
    set_target_properties(WrathOfEarthRE PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "Wrath of Earth RE"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.xxnukem.wrathofearthre"
        MACOSX_BUNDLE_ICON_FILE "WrathOfEarthRE.icns"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}")
    set_source_files_properties("${_woe_icons}/WrathOfEarthRE.icns"
        PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(WrathOfEarthRE PRIVATE "${_woe_icons}/WrathOfEarthRE.icns")
elseif(WIN32)
    enable_language(RC)
    configure_file("${PROJECT_SOURCE_DIR}/cmake/WoeVersion.rc.in"
        "${CMAKE_CURRENT_BINARY_DIR}/WoeVersion.rc" @ONLY)
    target_sources(WrathOfEarthRE PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/WoeVersion.rc")
    # Use an absolute icon path in the generated resource script.
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/woe_release_icon.rc"
        "1 ICON \"${_woe_icons}/WrathOfEarthRE.ico\"\n")
    target_sources(WrathOfEarthRE PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/woe_release_icon.rc")
endif()
install(TARGETS WrathOfEarthRE
    BUNDLE DESTINATION . COMPONENT WoeRelease
    RUNTIME DESTINATION . COMPONENT WoeRelease)
if(APPLE)
    install(CODE "include(BundleUtilities)\nfixup_bundle(\"\${CMAKE_INSTALL_PREFIX}/WrathOfEarthRE.app\" \"\" \"$<TARGET_FILE_DIR:SDL3::SDL3>\")\nexecute_process(COMMAND codesign --force --deep --sign - \"\${CMAKE_INSTALL_PREFIX}/WrathOfEarthRE.app\" RESULT_VARIABLE _signed)\nif(NOT _signed EQUAL 0)\nmessage(FATAL_ERROR \"Could not sign application bundle\")\nendif()" COMPONENT WoeRelease)
elseif(WIN32)
    configure_file("${PROJECT_SOURCE_DIR}/packaging/Diagnostico-GPU.cmd"
        "${CMAKE_CURRENT_BINARY_DIR}/Diagnostico-GPU.cmd" @ONLY NEWLINE_STYLE WIN32)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/Diagnostico-GPU.cmd" DESTINATION . COMPONENT WoeRelease)
    if(TARGET SDL3::SDL3-shared)
        install(FILES "$<TARGET_FILE:SDL3::SDL3-shared>" DESTINATION . COMPONENT WoeRelease)
    else()
        install(FILES "$<TARGET_FILE:SDL3::SDL3>" DESTINATION . COMPONENT WoeRelease)
    endif()
endif()
install(FILES "${PROJECT_SOURCE_DIR}/README.md" "${PROJECT_SOURCE_DIR}/LICENSE"
    "${PROJECT_SOURCE_DIR}/NOTICE" DESTINATION . COMPONENT WoeRelease)
install(FILES "${_woe_icons}/WrathOfEarthRE.png" DESTINATION . COMPONENT WoeRelease)
