# Both executables use the same version and minimum OS. The login item starts
# the enclosing app with --auto-start and never owns the user's settings.
add_executable(huhucapture-login MACOSX_BUNDLE src/platform/macos/LoginHelper.mm)
target_link_libraries(huhucapture-login PRIVATE "-framework AppKit")
set_target_properties(huhucapture huhucapture-login PROPERTIES
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_INFO_PLIST "${PROJECT_SOURCE_DIR}/build/macos/Info.plist.in"
    MACOSX_BUNDLE_BUNDLE_NAME huhucapture)
set_target_properties(huhucapture-login PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER io.github.NAMEWTA.huhucapture.login)
set_target_properties(huhucapture PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER io.github.NAMEWTA.huhucapture
    INSTALL_RPATH "@executable_path/../Frameworks")
add_dependencies(huhucapture huhucapture-login)
add_custom_command(TARGET huhucapture POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "$<TARGET_BUNDLE_DIR:huhucapture-login>"
        "$<TARGET_BUNDLE_CONTENT_DIR:huhucapture>/Library/LoginItems/huhucapture-login.app"
    VERBATIM)
set_property(TARGET huhucapture APPEND PROPERTY LINK_DEPENDS "$<TARGET_FILE:huhucapture-login>")

set(_icons "${PROJECT_BINARY_DIR}/package/huhucapture.iconset")
file(MAKE_DIRECTORY "${_icons}")
foreach(size IN ITEMS 16 32 128 256 512)
    math(EXPR retina "2 * ${size}")
    foreach(scale IN ITEMS "" "@2x")
        if(scale)
            set(pixels ${retina})
        else()
            set(pixels ${size})
        endif()
        configure_file("assets/brand/huhucapture-icon-${pixels}.png"
            "${_icons}/icon_${size}x${size}${scale}.png" COPYONLY)
    endforeach()
endforeach()
set(_icon "${PROJECT_BINARY_DIR}/package/huhucapture.icns")
execute_process(COMMAND iconutil -c icns -o "${_icon}" "${_icons}" COMMAND_ERROR_IS_FATAL ANY)
set_source_files_properties("${_icon}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
target_sources(huhucapture PRIVATE "${_icon}")
