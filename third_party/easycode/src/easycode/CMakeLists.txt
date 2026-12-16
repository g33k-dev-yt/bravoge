cmake_minimum_required(VERSION 3.21)

# --------------------------------------------------------------- core library
# Lint, formatter, runtime discovery and the windowless CLI. No widget code,
# so they can be tested headlessly and reused by other tools.
add_library(easycode_core STATIC
    core/lint.cpp
    core/format.cpp
    core/runtime.cpp
    core/cli.cpp
)

target_include_directories(easycode_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(easycode_core PUBLIC Qt6::Core)

# Version 0.1.1-beta: standalone EasyScript editor. Live lint uses the same
# rules as BravoGE, Format Document is deterministic and idempotent, and
# Check (F7) / Run (F5) start the real Bravo runtime (bravo.exe) instead of
# growing a second interpreter.
target_compile_definitions(easycode_core PUBLIC
    EASYCODE_VERSION="${EASYCODE_VERSION_STR}"
    EASYCODE_STUDIO="Moron Bytes Game Studio"
)

# ----------------------------------------------------------------- ui library
# The widgets live in their own library so tests and developer tools can drive
# the real MainWindow instead of a copy of it.
add_library(easycode_ui STATIC
    ui/theme.cpp
    ui/highlighter.cpp
    ui/editor.cpp
    ui/main_window.cpp
)

target_include_directories(easycode_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(easycode_ui PUBLIC easycode_core Qt6::Gui Qt6::Widgets)

# -------------------------------------------------------------------- app exe
add_executable(EasyCode WIN32
    main.cpp
    easycode.rc
)

target_link_libraries(EasyCode PRIVATE easycode_ui)

set_target_properties(EasyCode PROPERTIES
    OUTPUT_NAME "EasyCode"
    WIN32_EXECUTABLE ON
)

# Ship the icon and wordmark next to the exe so the theme loads from disk in
# development and the window icon is always available.
add_custom_command(TARGET EasyCode POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/../../assets
            $<TARGET_FILE_DIR:EasyCode>/assets
    COMMENT "Copying Easy-Code assets")
