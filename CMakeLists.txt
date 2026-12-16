cmake_minimum_required(VERSION 3.21)

project(BravoGE
    VERSION 0.3.2
    DESCRIPTION "BravoGE - A Moron Bytes Game Studio Product"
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

add_subdirectory(src/bravoge)

# Easy-Code (EasyScript editor) is developed in its own repository,
# g33k-dev-yt/easy-code, and a copy of its source is bundled here so every
# BravoGE package ships EasyCode.exe next to BravoGE.exe. The copy is kept in
# sync by tools\sync_easycode.bat; EasyCode.exe is a standalone product and
# BravoGE itself does not call into it.
add_subdirectory(third_party/easycode)

option(BRAVOGE_BUILD_TESTS "Build the BravoGE test suite" ON)
if(BRAVOGE_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()

option(BRAVOGE_BUILD_TOOLS "Build developer tools (offscreen screenshot generator)" OFF)
if(BRAVOGE_BUILD_TOOLS)
    add_subdirectory(tools)
endif()
