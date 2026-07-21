# ---------------------------------------------------------------------------
#  Builds Dear ImGui (vendored in ext/) as a static library `imgui`, wired to
#  the GLFW + OpenGL3 backends. GLFW is located via CONFIG package, then
#  pkg-config, then a manual search — so it resolves on Homebrew (macOS),
#  apt/dnf (Linux), and vcpkg/manual installs (Windows).
# ---------------------------------------------------------------------------
set(MTK_EXT_DIR ${CMAKE_SOURCE_DIR}/ext)

add_library(imgui STATIC
    ${MTK_EXT_DIR}/imgui.cpp
    ${MTK_EXT_DIR}/imgui_draw.cpp
    ${MTK_EXT_DIR}/imgui_tables.cpp
    ${MTK_EXT_DIR}/imgui_widgets.cpp
    ${MTK_EXT_DIR}/imgui_demo.cpp
    ${MTK_EXT_DIR}/imgui_impl_glfw.cpp
    ${MTK_EXT_DIR}/imgui_impl_opengl3.cpp)

target_include_directories(imgui PUBLIC ${MTK_EXT_DIR})

# --- Locate GLFW ------------------------------------------------------------
find_package(glfw3 CONFIG QUIET)
if(TARGET glfw)
    target_link_libraries(imgui PUBLIC glfw)
    message(STATUS "GLFW: found via CONFIG package")
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(GLFW QUIET glfw3)
    endif()
    if(GLFW_FOUND)
        target_include_directories(imgui PUBLIC ${GLFW_INCLUDE_DIRS})
        target_link_directories(imgui PUBLIC ${GLFW_LIBRARY_DIRS})
        target_link_libraries(imgui PUBLIC ${GLFW_LIBRARIES})
        message(STATUS "GLFW: found via pkg-config (${GLFW_VERSION})")
    else()
        # Manual fallback: search common prefixes (incl. Homebrew).
        find_path(GLFW_INCLUDE_DIR GLFW/glfw3.h
            PATHS /opt/homebrew/include /usr/local/include /usr/include)
        find_library(GLFW_LIBRARY NAMES glfw glfw3
            PATHS /opt/homebrew/lib /usr/local/lib /usr/lib)
        if(GLFW_INCLUDE_DIR AND GLFW_LIBRARY)
            target_include_directories(imgui PUBLIC ${GLFW_INCLUDE_DIR})
            target_link_libraries(imgui PUBLIC ${GLFW_LIBRARY})
            message(STATUS "GLFW: found manually at ${GLFW_LIBRARY}")
        else()
            # Last resort: fetch + build GLFW from source so the project is
            # self-contained and needs no system package on any platform.
            message(STATUS "GLFW: not installed — fetching and building from source")
            include(FetchContent)
            set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
            set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
            set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
            set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
            FetchContent_Declare(
                glfw
                GIT_REPOSITORY https://github.com/glfw/glfw.git
                GIT_TAG        3.4)
            FetchContent_MakeAvailable(glfw)
            target_link_libraries(imgui PUBLIC glfw)
        endif()
    endif()
endif()

# --- Platform GL + windowing system libraries -------------------------------
if(APPLE)
    target_link_libraries(imgui PUBLIC
        "-framework OpenGL" "-framework Cocoa"
        "-framework IOKit" "-framework CoreVideo")
elseif(WIN32)
    target_link_libraries(imgui PUBLIC opengl32)
else()
    find_package(OpenGL REQUIRED)
    target_link_libraries(imgui PUBLIC OpenGL::GL ${CMAKE_DL_LIBS})
endif()

add_library(mtk::imgui ALIAS imgui)
