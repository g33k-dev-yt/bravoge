cmake_minimum_required(VERSION 3.21)

# ----------------------------------------------------------------- core library
# Project + theme logic lives here, with no window code, so it can be tested
# headlessly and reused later by an export/preview tool.
# CRC-32 and raw deflate/inflate come from the zlib that already ships inside
# Qt (Qt6::Core exports it under z_-prefixed names via Qt6::ZlibPrivate). That
# is all PNG and the .brv ZIP container need, so no extra ZIP dependency and
# no download: the build stays self-contained.
find_package(Qt6 6.5 REQUIRED COMPONENTS ZlibPrivate)

add_library(bravoge_core STATIC
    project/project.cpp
    project/recent_projects.cpp
    project/template_writer.cpp
    project/easyscript_lint.cpp
    project/preview.cpp
    project/assets.cpp
    project/package.cpp
    project/recovery.cpp
    project/scene.cpp
    project/extras.cpp
    project/app_settings.cpp
    project/crash_log.cpp
    project/file_watch.cpp
    project/cli.cpp
    ui/theme.cpp
)

target_include_directories(bravoge_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../../include
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(bravoge_core PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets Qt6::ZlibPrivate)

# Version 0.3.2-beta: bundles Easy-Code 0.1.1 (EasyCode.exe, built from
# third_party/easycode) next to BravoGE.exe and updates the About and start
# screens; the room/view/editor work below is unchanged from 0.3.0.
#
# Version 0.3.0-beta: real Rooms, UI and 3D editors (rooms.json, ui.json,
# world3d.json) whose data is compiled into the generated src/main.es, plus the
# G1-G14 sidequests: Find/Replace, keyboard shortcuts dialog, Settings (runtime
# path, 100/125/150% scale, colour-blind-safe palette), contrast report,
# Save Log, New Game templates, window state, external change detection,
# large-file guard, crash report dialog, --validate/--version/--help CLI.
# Built on 0.2.x's Unity + PICO-8 workspace, scene system, editor, preview,
# export, sprites, maps, audio and autosave/recovery.
set(BRAVOGE_VERSION_LABEL "${PROJECT_VERSION}")

target_compile_definitions(bravoge_core PUBLIC
    BRAVOGE_VERSION="${BRAVOGE_VERSION_LABEL}"
    BRAVOGE_STUDIO="Moron Bytes Game Studio"
)

# ------------------------------------------------------------------- ui library
# The widgets live in their own library so tests and developer tools can drive
# the real MainWindow instead of a copy of it.
add_library(bravoge_ui STATIC
    ui/main_window.cpp
    ui/start_screen.cpp
    ui/workspace.cpp
    ui/sprite_editor.cpp
    ui/map_editor.cpp
    ui/audio_panel.cpp
    ui/easyscript_highlighter.cpp
    ui/about_dialog.cpp
    ui/log_panel.cpp
    ui/pixel_icons.cpp
    ui/scene_view.cpp
    ui/project_panel.cpp
    ui/inspector_panel.cpp
    ui/extras_editors.cpp
)

target_include_directories(bravoge_ui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../../include
)

target_link_libraries(bravoge_ui PUBLIC bravoge_core Qt6::Widgets)

# ---------------------------------------------------------------------- app exe
add_executable(BravoGE WIN32
    main.cpp
    bravoge.rc
)

target_link_libraries(BravoGE PRIVATE bravoge_ui)

set_target_properties(BravoGE PROPERTIES
    OUTPUT_NAME "BravoGE"
    WIN32_EXECUTABLE ON
)

# Ship the stylesheet and branding next to the exe so the theme loads from disk
# in development; it is also compiled in as a fallback (see theme.cpp).
add_custom_command(TARGET BravoGE POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/../../assets
            $<TARGET_FILE_DIR:BravoGE>/assets
    COMMENT "Copying BravoGE assets")
