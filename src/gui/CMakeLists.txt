# ---------------------------------------------------------------------------
#  AbschiebeRucksack — the GUI executable.
#  Links the analysis/core libraries plus Dear ImGui (GLFW + OpenGL backends).
# ---------------------------------------------------------------------------
add_executable(AbschiebeRucksack
    main.cpp
    Application.cpp
    Theme.cpp
    LogBufferSink.cpp)

target_link_libraries(AbschiebeRucksack PRIVATE
    mtk::core
    mtk::analysis
    mtk::imgui)

# On macOS, silence the OpenGL-deprecation warnings from the system headers.
if(APPLE)
    target_compile_definitions(AbschiebeRucksack PRIVATE GL_SILENCE_DEPRECATION)
endif()

set_target_properties(AbschiebeRucksack PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
