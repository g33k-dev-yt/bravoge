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

# Drives the real MainWindow offscreen: start screen wording, disabled planned
# buttons, dirty tracking, saving and the unsaved-changes guard.
add_executable(test_ui test_ui.cpp)
target_link_libraries(test_ui PRIVATE bravoge_ui Qt6::Test Qt6::Widgets)
add_test(NAME test_ui COMMAND test_ui)
set_tests_properties(test_ui PROPERTIES
    ENVIRONMENT "${_bravoge_test_env}"
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${_qt_bin_dir}"
)
