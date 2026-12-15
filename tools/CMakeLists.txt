# Developer tools. Not shipped with the app; built only with -DBRAVOGE_BUILD_TOOLS=ON.

# Renders the real screens offscreen to PNG files, so the UI can be reviewed
# without a display and without a screenshot tool. Usage:
#   bravoge_screenshot <output-folder>
add_executable(bravoge_screenshot screenshot.cpp)
target_link_libraries(bravoge_screenshot PRIVATE bravoge_ui Qt6::Widgets)
