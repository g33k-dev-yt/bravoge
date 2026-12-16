cmake_minimum_required(VERSION 3.21)

# Easy-Code builds two ways:
#   * standalone: this file is the top-level project (project(), tests, tools);
#   * bundled: BravoGE adds this folder with add_subdirectory(easycode) and
#     only the EasyCode target, its libraries and assets are used.
set(EASYCODE_TOP_LEVEL OFF)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(EASYCODE_TOP_LEVEL ON)
endif()

if(EASYCODE_TOP_LEVEL)
    project(EasyCode
        VERSION 0.1.0
        DESCRIPTION "Easy-Code - A Moron Bytes Game Studio Product"
        LANGUAGES CXX)

    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)

    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTORCC ON)
    set(CMAKE_INCLUDE_CURRENT_DIR ON)

    if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
        set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
    endif()

    if(MSVC)
        # /utf-8 so Polish text in sources and logs survives the compiler.
        add_compile_options(/utf-8 /permissive- /W4)
    else()
        add_compile_options(-Wall -Wextra)
    endif()

    find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets)

    if(WIN32)
        enable_language(RC)
    endif()

    set(EASYCODE_VERSION_STR "${PROJECT_VERSION}")
endif()

if(NOT DEFINED EASYCODE_VERSION_STR)
    set(EASYCODE_VERSION_STR "0.1.0")
endif()

add_subdirectory(src/easycode)

if(EASYCODE_TOP_LEVEL)
    option(EASYCODE_BUILD_TESTS "Build the Easy-Code test suite" ON)
    if(EASYCODE_BUILD_TESTS)
        enable_testing()
        find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
        add_subdirectory(tests)
    endif()

    option(EASYCODE_BUILD_TOOLS "Build developer tools (offscreen screenshot generator)" OFF)
    if(EASYCODE_BUILD_TOOLS)
        add_subdirectory(tools)
    endif()
endif()
