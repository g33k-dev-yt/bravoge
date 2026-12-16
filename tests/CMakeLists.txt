# BravoGE tests. Every target links the same libraries the app uses, so a
# passing test says something about the shipped code, not a copy of it.

get_filename_component(_qt_bin_dir "${Qt6_DIR}/../../../bin" ABSOLUTE)

# Headless Qt: the offscreen platform needs to be told where system fonts live
# on Windows, otherwise text renders with no glyphs.
set(_bravoge_test_env
    "QT_QPA_PLATFORM=offscreen"
    "QT_LOGGING_RULES=*.debug=false"
)
if(WIN32)
    list(APPEND _bravoge_test_env "QT_QPA_FONTDIR=C:/Windows/Fonts")
endif()

function(bravoge_add_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE bravoge_core Qt6::Test Qt6::Widgets)
    target_include_directories(${name} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../include
        ${CMAKE_CURRENT_SOURCE_DIR}/../src/bravoge
    )
    add_test(NAME ${name} COMMAND ${name})
    # ctest runs from any shell: put the Qt DLLs on PATH for the test process.
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "${_bravoge_test_env}"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_qt_bin_dir}"
    )
endfunction()

bravoge_add_test(test_project)
bravoge_add_test(test_lint)
bravoge_add_test(test_theme)
# Runtime discovery and the parser for Bravo's stderr messages.
bravoge_add_test(test_preview)
# Indexed PNG, sprites, maps, WAV inspection/import and sound names.
bravoge_add_test(test_assets)
# Validation rules, .brv writer/reader and (opt-in) the real Bravo runtime.
bravoge_add_test(test_export)
# Autosave recovery copy: format, staleness check and cleanup.
bravoge_add_test(test_recovery)
# Scene objects, built-in script presets, custom scripts and the generated
# src/main.es code.
bravoge_add_test(test_scene)
# Rooms, UI / HUD and 3D wireframes: JSON files, code generation and, opt-in,
# drawing the generated program in the real Bravo runtime.
bravoge_add_test(test_extras)
# 0.3.0 sidequest features: settings, colour-blind palette and contrast report,
# crash bookkeeping, external file fingerprints, the windowless CLI and the
# New Game templates.
bravoge_add_test(test_features)

# The syntax highlighter lives in the UI library (QSyntaxHighlighter is QtGui),
# so it links bravoge_ui like test_ui does.
add_executable(test_highlighter test_highlighter.cpp)
target_link_libraries(test_highlighter PRIVATE bravoge_ui Qt6::Test Qt6::Widgets)
add_test(NAME test_highlighter COMMAND test_highlighter)
set_tests_properties(test_highlighter PROPERTIES
    ENVIRONMENT "${_bravoge_test_env}"
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_qt_bin_dir}"
)

# A tiny stand-in for the Bravo runtime (bravo.exe), used only by test_ui to
# drive Run and Stop without opening a real game window.
add_executable(fake_bravo fake_bravo.cpp)

# Drives the real MainWindow offscreen: start screen wording, disabled planned
# buttons, dirty tracking, saving, the unsaved-changes guard and preview.
add_executable(test_ui test_ui.cpp)
target_link_libraries(test_ui PRIVATE bravoge_ui Qt6::Test Qt6::Widgets)
add_dependencies(test_ui fake_bravo)
target_compile_definitions(test_ui PRIVATE FAKE_BRAVO_PATH="$<TARGET_FILE:fake_bravo>")
add_test(NAME test_ui COMMAND test_ui)
set_tests_properties(test_ui PROPERTIES
    ENVIRONMENT "${_bravoge_test_env}"
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_qt_bin_dir}"
)

# Drives the 0.2.1 Scene mode through the real MainWindow offscreen: adding an
# object or a script, the Inspector, the Scene view, presets, custom scripts,
# saving, the console prompt and recovery.
add_executable(test_scene_ui test_scene_ui.cpp)
target_link_libraries(test_scene_ui PRIVATE bravoge_ui Qt6::Test Qt6::Widgets)
add_test(NAME test_scene_ui COMMAND test_scene_ui)
set_tests_properties(test_scene_ui PROPERTIES
    ENVIRONMENT "${_bravoge_test_env}"
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_qt_bin_dir}"
)
