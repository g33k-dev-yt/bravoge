cmake_minimum_required(VERSION 3.21)

# ----------------------------------------------------------------- core library
# Project + theme logic lives here, with no window code, so it can be tested
# headlessly and reused later by an export/preview tool.
add_library(bravoge_core STATIC
    project/project.cpp
    project/recent_projects.cpp
    project/template_writer.cpp
    project/easyscript_lint.cpp
    project/preview.cpp
    ui/theme.cpp
)

target_include_directories(bravoge_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../../include
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(bravoge_core PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets)

# Version 0.1.0: projects and saving (Stage 1), the EasyScript editor
# (Stage 2) and live preview in the real Bravo runtime (Stage 3).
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
    ui/easyscript_highlighter.cpp
    ui/about_dialog.cpp
    ui/log_panel.cpp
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
