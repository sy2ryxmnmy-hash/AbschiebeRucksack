# ===========================================================================
#  Memory Forensics Toolkit — root build script
#
#  Supported hosts : Windows 10/11 (x64), Linux, macOS (Intel + Apple Silicon)
#  Supported build : MSVC, GCC, Clang (incl. Apple Clang)
#  Standards       : C17 for low-level parsers, C++20 for everything else
#
#  The project is split into per-module static libraries under src/. This root
#  script sets global policy (standards, warnings, platform defines) and then
#  descends into each module. Modules are added incrementally as they land.
# ===========================================================================
cmake_minimum_required(VERSION 3.20)

project(AbschiebeRucksack
        VERSION 0.1.0
        DESCRIPTION "AbschiebeRucksack — Cross-platform Memory Forensics Toolkit"
        LANGUAGES C CXX)

# --- Language standards -----------------------------------------------------
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile_commands.json for clangd / IDE tooling.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Default to a Release build when the user did not specify one.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "RelWithDebInfo" CACHE STRING "" FORCE)
endif()

# Single output tree keeps binaries/plugins easy to locate at runtime.
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# --- Options ----------------------------------------------------------------
option(MTK_BUILD_TESTS "Build the Catch2 unit tests" ON)
option(MTK_BUILD_GUI   "Build the Dear ImGui GUI (needs GLFW/OpenGL)" ON)

# ===========================================================================
#  Interface target carrying compiler flags + platform defines.
#  Every module links this to inherit consistent warnings and macros.
# ===========================================================================
add_library(mtk_options INTERFACE)
target_include_directories(mtk_options INTERFACE ${CMAKE_SOURCE_DIR}/include)

# Per-compiler warning flags.
if(MSVC)
    target_compile_options(mtk_options INTERFACE /W4 /permissive- /Zc:__cplusplus)
    # Silence MSVC's insistence on the _s CRT variants; we guard usage ourselves.
    target_compile_definitions(mtk_options INTERFACE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(mtk_options INTERFACE
        -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

# Per-platform definitions and system libraries.
if(WIN32)
    target_compile_definitions(mtk_options INTERFACE
        NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
elseif(APPLE)
    # macOS: nothing special for the core libs; GUI frameworks are linked by
    # the gui module. Homebrew include/lib paths are picked up here so
    # find_package can locate GLFW etc. on both Intel and Apple Silicon.
    foreach(_brew /opt/homebrew /usr/local)
        if(EXISTS ${_brew})
            list(APPEND CMAKE_PREFIX_PATH ${_brew})
        endif()
    endforeach()
    set(CMAKE_PREFIX_PATH "${CMAKE_PREFIX_PATH}" CACHE STRING "" FORCE)
elseif(UNIX)
    # Linux: dynamic loader library for the plugin system (dlopen/dlsym).
    target_link_libraries(mtk_options INTERFACE ${CMAKE_DL_LIBS})
endif()

# Threads are required across the board (background loaders, thread pool).
find_package(Threads REQUIRED)
target_link_libraries(mtk_options INTERFACE Threads::Threads)

# ===========================================================================
#  Modules (added incrementally as each is implemented).
# ===========================================================================
add_subdirectory(src/core)
add_subdirectory(src/analysis)

if(MTK_BUILD_GUI)
    include(${CMAKE_SOURCE_DIR}/cmake/imgui.cmake)
    add_subdirectory(src/gui)
endif()

if(MTK_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# --- Configuration summary --------------------------------------------------
message(STATUS "==== MemoryToolkit configuration ====")
message(STATUS "  Platform      : ${CMAKE_SYSTEM_NAME}")
message(STATUS "  Compiler      : ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "  Build type    : ${CMAKE_BUILD_TYPE}")
message(STATUS "  Tests         : ${MTK_BUILD_TESTS}")
message(STATUS "  GUI           : ${MTK_BUILD_GUI}")
message(STATUS "=====================================")
