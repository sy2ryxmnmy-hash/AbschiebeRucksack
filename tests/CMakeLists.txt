# ---------------------------------------------------------------------------
#  Unit tests (Catch2 v3). Catch2 is fetched automatically so no system
#  install is required on Windows, Linux, or macOS.
# ---------------------------------------------------------------------------
include(FetchContent)

FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.5.4
)
FetchContent_MakeAvailable(Catch2)

add_executable(mtk_tests
    test_core.cpp
    test_analysis.cpp)

target_link_libraries(mtk_tests PRIVATE
    mtk::core
    mtk::analysis
    Catch2::Catch2WithMain)

# Register with CTest, auto-discovering each TEST_CASE.
list(APPEND CMAKE_MODULE_PATH ${Catch2_SOURCE_DIR}/extras)
include(Catch)
catch_discover_tests(mtk_tests)
